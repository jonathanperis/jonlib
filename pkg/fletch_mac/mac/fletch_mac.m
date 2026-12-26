#if !__has_feature(objc_arc)
#error "pkg/fletch_mac requires -fobjc-arc"
#endif

#import <AppKit/AppKit.h>
#import <AudioToolbox/AudioToolbox.h>
#import <Foundation/Foundation.h>
#import <GameController/GameController.h>
#import <CoreHaptics/CoreHaptics.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <dispatch/dispatch.h>
#include <mach/mach_time.h>
#include <math.h>
#include <os/lock.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "fletch_mac.h"

#define FLETCH_EV_CAP 512u
#define FLETCH_TEX_INIT_CAP 32u
#define FLETCH_RING_SLOTS 3

static const char *const kFletchMetalShaderSource =
    "#include <metal_stdlib>\n"
    "using namespace metal;\n"
    "\n"
    "struct FletchVertex2D {\n"
    "    float px;\n"
    "    float py;\n"
    "    float u;\n"
    "    float v;\n"
    "    uchar r;\n"
    "    uchar g;\n"
    "    uchar b;\n"
    "    uchar a;\n"
    "};\n"
    "\n"
    "struct FletchUniforms {\n"
    "    float viewport_w;\n"
    "    float viewport_h;\n"
    "    float pad0;\n"
    "    float pad1;\n"
    "};\n"
    "\n"
    "struct FletchVertex3D {\n"
    "    float px;\n"
    "    float py;\n"
    "    float pz;\n"
    "    float nx;\n"
    "    float ny;\n"
    "    float nz;\n"
    "    float u;\n"
    "    float v;\n"
    "    uchar r;\n"
    "    uchar g;\n"
    "    uchar b;\n"
    "    uchar a;\n"
    "};\n"
    "\n"
    "struct FletchUniforms3D {\n"
    "    float mvp[16];\n"
    "    float4 camera_pos;\n"
    "    float4 ambient;\n"
    "    float4 mat_albedo;\n"
    "    float4 mat_pbr;\n"
    "    float4 mat_emissive;\n"
    "    float4 l0_pos_kind;\n"
    "    float4 l0_dir_range;\n"
    "    float4 l0_color_int;\n"
    "    float4 l0_cone;\n"
    "    float4 l1_pos_kind;\n"
    "    float4 l1_dir_range;\n"
    "    float4 l1_color_int;\n"
    "    float4 l1_cone;\n"
    "    float4 l2_pos_kind;\n"
    "    float4 l2_dir_range;\n"
    "    float4 l2_color_int;\n"
    "    float4 l2_cone;\n"
    "    float4 l3_pos_kind;\n"
    "    float4 l3_dir_range;\n"
    "    float4 l3_color_int;\n"
    "    float4 l3_cone;\n"
    "};\n"
    "\n"
    "struct FletchEnvShadowUniforms {\n"
    "    float light_vp[16];\n"
    "    float4 shadow_params;\n"
    "    float4 sky_zenith;\n"
    "    float4 sky_horizon;\n"
    "    float4 sky_ground;\n"
    "    float4 sun_dir_ibl;\n"
    "};\n"
    "\n"
    "struct FletchExt3DUniforms {\n"
    "    float4 pbr_ext;\n"
    "    float4 sss_color_wrap;\n"
    "    float4 fog_color_mode;\n"
    "    float4 fog_params;\n"
    "    float4 fog_height;\n"
    "    float light_vp1[16];\n"
    "    float4 csm_params;\n"
    "    float4 extra_meta;\n"
    "    float4 extra_lights[48];\n"
    "};\n"
    "\n"
    "static inline bool fletch_ext_is_active(constant FletchExt3DUniforms &ext) {\n"
    "    return ext.pbr_ext.x > 0.5f || ext.pbr_ext.y > 0.0f || ext.pbr_ext.w > 0.0f ||\n"
    "           ext.fog_color_mode.w > 0.5f || ext.extra_meta.x > 0.5f ||\n"
    "           ext.csm_params.x > 0.5f || ext.csm_params.z > 0.0f;\n"
    "}\n"
    "\n"
    "static inline float fletch_ggx_ndf(float ndh, float a2) {\n"
    "    float d = ndh * ndh * (a2 - 1.0f) + 1.0f;\n"
    "    return a2 / max(3.14159265f * d * d, 1e-6f);\n"
    "}\n"
    "\n"
    "static inline float fletch_smith_ggx(float ndv, float ndl, float k) {\n"
    "    return (ndv / max(ndv * (1.0f - k) + k, 1e-6f)) * (ndl / max(ndl * (1.0f - k) + k, 1e-6f));\n"
    "}\n"
    "\n"
    "static inline float3 fletch_srgb_to_linear3(float3 c) {\n"
    "    float3 x = clamp(c, float3(0.0f), float3(1.0f));\n"
    "    float3 lo = x / 12.92f;\n"
    "    float3 hi = pow((x + float3(0.055f)) / 1.055f, float3(2.4f));\n"
    "    return select(hi, lo, x <= float3(0.04045f));\n"
    "}\n"
    "\n"
    "static inline float3 fletch_eval_ggx_light(\n"
    "    float3 wpos, float3 nn, float3 vdir, float3 base_rgb, float metal, float rough,\n"
    "    constant FletchExt3DUniforms &ext,\n"
    "    float4 pos_kind, float4 dir_range, float4 color_int, float4 cone_p\n"
    ") {\n"
    "    int kind = int(pos_kind.w + 0.5f);\n"
    "    if (kind == 0) return float3(0.0f);\n"
    "    float3 lvec = float3(0.0f);\n"
    "    float atten = 0.0f;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dir_range.xyz);\n"
    "        lvec = (ll > 1e-8f) ? (dir_range.xyz / ll) : float3(0.0f);\n"
    "        atten = 1.0f;\n"
    "    } else {\n"
    "        float3 to_l = pos_kind.xyz - wpos;\n"
    "        float dist = length(to_l);\n"
    "        if (dist <= 0.0001f) return float3(0.0f);\n"
    "        lvec = to_l / dist;\n"
    "        float norm = (dir_range.w > 0.001f) ? clamp(1.0f - dist / dir_range.w, 0.0f, 1.0f) : 1.0f;\n"
    "        float d_att = (norm * norm) / (1.0f + 0.09f * dist + 0.032f * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dir_range.xyz);\n"
    "            float3 axis = (al > 1e-8f) ? (dir_range.xyz / al) : float3(0.0f);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cone_p.x - cone_p.y, 0.0001f);\n"
    "            atten = d_att * clamp((ct - cone_p.y) / span, 0.0f, 1.0f);\n"
    "        } else {\n"
    "            atten = d_att;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0f) return float3(0.0f);\n"
    "    float ndl = max(dot(nn, lvec), 0.0f);\n"
    "    float ndv = max(dot(nn, vdir), 0.001f);\n"
    "    float r = clamp(rough, 0.04f, 1.0f);\n"
    "    float a2 = r * r * r * r;\n"
    "    float k = ((r + 1.0f) * (r + 1.0f)) * 0.125f;\n"
    "    float f0_d = 0.04f * clamp(ext.extra_meta.y, 0.0f, 2.0f);\n"
    "    float3 f0 = mix(float3(f0_d), base_rgb, metal);\n"
    "    float3 diff = float3(0.0f);\n"
    "    float3 spec = float3(0.0f);\n"
    "    if (ndl > 0.0f) {\n"
    "        float3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        float3 hn = (hl > 1e-8f) ? (hv / hl) : nn;\n"
    "        float ndh = max(dot(nn, hn), 0.0f);\n"
    "        float hdv = max(dot(hn, vdir), 0.0f);\n"
    "        float om = 1.0f - hdv; float om2 = om * om; float sch = om2 * om2 * om;\n"
    "        float3 fr = f0 + (1.0f - f0) * sch;\n"
    "        float3 kd = (float3(1.0f) - fr) * (1.0f - metal);\n"
    "        diff = kd * base_rgb * ndl;\n"
    "        float denom = max(4.0f * ndv * ndl, 1e-4f);\n"
    "        spec = fr * (fletch_ggx_ndf(ndh, a2) * fletch_smith_ggx(ndv, ndl, k) / denom) * ndl;\n"
    "        if (ext.pbr_ext.y > 0.0f) {\n"
    "            float cr = clamp(ext.pbr_ext.z, 0.04f, 1.0f);\n"
    "            float ca2 = cr * cr * cr * cr;\n"
    "            float ck = ((cr + 1.0f) * (cr + 1.0f)) * 0.125f;\n"
    "            float cf = (0.04f + 0.96f * sch) * clamp(ext.pbr_ext.y, 0.0f, 1.0f);\n"
    "            float cs = (fletch_ggx_ndf(ndh, ca2) * fletch_smith_ggx(ndv, ndl, ck) / denom) * cf * ndl;\n"
    "            spec = spec * (1.0f - cf * 0.5f) + float3(cs);\n"
    "        }\n"
    "    }\n"
    "    float3 sss = float3(0.0f);\n"
    "    if (ext.pbr_ext.w > 0.0f) {\n"
    "        float wrap = clamp(ext.sss_color_wrap.w, 0.0f, 1.0f);\n"
    "        float wndl = clamp((dot(nn, lvec) + wrap) / (1.0f + wrap), 0.0f, 1.0f);\n"
    "        float back = max(dot(vdir, -lvec), 0.0f);\n"
    "        float sa = (wndl * 0.5f + back * back * 0.5f) * clamp(ext.pbr_ext.w, 0.0f, 2.0f) * (1.0f - metal);\n"
    "        sss = fletch_srgb_to_linear3(ext.sss_color_wrap.xyz) * base_rgb * sa;\n"
    "    }\n"
    "    return (diff + spec + sss) * color_int.xyz * (color_int.w * atten);\n"
    "}\n"
    "\n"
    "static inline float2 fletch_vogel(int i, int total, float rot) {\n"
    "    float r = sqrt((float(i) + 0.5f) / float(total));\n"
    "    float th = float(i) * 2.39996323f + rot;\n"
    "    return float2(cos(th) * r, sin(th) * r);\n"
    "}\n"
    "\n"
    "static inline float3 fletch_eval_sky_rgb(float3 dir, constant FletchEnvShadowUniforms &env, float max_rgb);\n"
    "\n"
    "static inline float3 fletch_apply_fog(float3 col, float3 wpos, float3 cam_pos, constant FletchExt3DUniforms &ext, constant FletchEnvShadowUniforms &env, float max_rgb) {\n"
    "    float mode = ext.fog_color_mode.w;\n"
    "    if (mode < 0.5f || ext.fog_height.z <= 0.0f) return col;\n"
    "    float dist = length(wpos - cam_pos);\n"
    "    float fd = 0.0f;\n"
    "    if (mode < 1.5f) {\n"
    "        fd = clamp((dist - ext.fog_params.x) / max(ext.fog_params.y - ext.fog_params.x, 0.0001f), 0.0f, 1.0f);\n"
    "    } else if (mode < 2.5f) {\n"
    "        fd = clamp(1.0f - exp(-ext.fog_params.z * dist), 0.0f, 1.0f);\n"
    "    } else {\n"
    "        float d = ext.fog_params.z * dist;\n"
    "        fd = clamp(1.0f - exp(-(d * d)), 0.0f, 1.0f);\n"
    "    }\n"
    "    float fh = 0.0f;\n"
    "    if (ext.fog_height.y > 0.0f && ext.fog_params.w > 0.0f) {\n"
    "        float dy = max(wpos.y - ext.fog_height.x, 0.0f);\n"
    "        fh = clamp(exp(-dy * ext.fog_params.w) * ext.fog_height.y * (1.0f - exp(-dist * 0.08f)), 0.0f, 1.0f);\n"
    "    }\n"
    "    float ff = clamp(max(fd, fh), 0.0f, ext.fog_height.z);\n"
    "    float3 fcol = ext.fog_color_mode.xyz;\n"
    "    if (ext.fog_height.w > 0.0f) {\n"
    "        float3 sc = fletch_eval_sky_rgb(wpos - cam_pos, env, max_rgb);\n"
    "        fcol = mix(fcol, sc, ext.fog_height.w);\n"
    "    }\n"
    "    return mix(col, fcol, ff);\n"
    "}\n"
    "\n"
    "struct FletchInstance3D {\n"
    "    float model[16];\n"
    "    float4 tint;\n"
    "};\n"
    "\n"
    "struct FletchSkyboxUniforms {\n"
    "    float inv_vp[16];\n"
    "    float4 cam_pos;\n"
    "};\n"
    "\n"
    "struct Varyings {\n"
    "    float4 position [[position]];\n"
    "    float2 uv;\n"
    "    float4 color;\n"
    "};\n"
    "\n"
    "struct Varyings3D {\n"
    "    float4 position [[position]];\n"
    "    float3 wpos;\n"
    "    float3 wnrm;\n"
    "    float2 uv;\n"
    "    float3 other;\n"
    "    float3 dir0;\n"
    "    float3 base_rgb;\n"
    "    float alpha;\n"
    "};\n"
    "\n"
    "struct VaryingsSky {\n"
    "    float4 position [[position]];\n"
    "    float2 ndc;\n"
    "};\n"
    "\n"
    "static inline float3 fletch_eval_sky_rgb(float3 dir, constant FletchEnvShadowUniforms &env, float max_rgb) {\n"
    "    float dl = length(dir);\n"
    "    float3 d = (dl > 1e-8f) ? (dir / dl) : float3(0.0f);\n"
    "    float up = clamp(d.y, 0.0f, 1.0f);\n"
    "    float dn = clamp(-d.y, 0.0f, 1.0f);\n"
    "    float mid = 1.0f - up - dn;\n"
    "    float3 col = env.sky_horizon.xyz * mid + env.sky_zenith.xyz * up + env.sky_ground.xyz * dn;\n"
    "    float sun_glow = env.sun_dir_ibl.w;\n"
    "    if (sun_glow > 0.0f) {\n"
    "        float sl = length(env.sun_dir_ibl.xyz);\n"
    "        float3 sdir = (sl > 1e-8f) ? (env.sun_dir_ibl.xyz / sl) : float3(0.0f, 1.0f, 0.0f);\n"
    "        float sd = max(dot(d, sdir), 0.0f);\n"
    "        float g2 = sd * sd;\n"
    "        float g8 = g2 * g2 * g2 * g2;\n"
    "        float g32 = g8 * g8 * g8 * g8;\n"
    "        col += float3(1.0f, 0.96f, 0.85f) * (g32 * sun_glow);\n"
    "    }\n"
    "    return clamp(col, 0.0f, max_rgb);\n"
    "}\n"
    "\n"
    "static inline float3 fletch_eval_light(\n"
    "    float3 wpos,\n"
    "    float3 nn,\n"
    "    float3 vdir,\n"
    "    float3 base_rgb,\n"
    "    float diff_factor,\n"
    "    float3 spec_tint,\n"
    "    float shininess,\n"
    "    float mat_spec,\n"
    "    float4 pos_kind,\n"
    "    float4 dir_range,\n"
    "    float4 color_int,\n"
    "    float4 cone_p\n"
    ") {\n"
    "    int kind = int(pos_kind.w + 0.5f);\n"
    "    if (kind == 0) return float3(0.0f);\n"
    "    float3 lvec = float3(0.0f);\n"
    "    float atten = 0.0f;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dir_range.xyz);\n"
    "        lvec = (ll > 1e-8f) ? (dir_range.xyz / ll) : float3(0.0f);\n"
    "        atten = 1.0f;\n"
    "    } else {\n"
    "        float3 to_l = pos_kind.xyz - wpos;\n"
    "        float dist = length(to_l);\n"
    "        if (dist <= 0.0001f) return float3(0.0f);\n"
    "        lvec = to_l / dist;\n"
    "        float norm = (dir_range.w > 0.001f) ? clamp(1.0f - dist / dir_range.w, 0.0f, 1.0f) : 1.0f;\n"
    "        float d_att = (norm * norm) / (1.0f + 0.09f * dist + 0.032f * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dir_range.xyz);\n"
    "            float3 axis = (al > 1e-8f) ? (dir_range.xyz / al) : float3(0.0f);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cone_p.x - cone_p.y, 0.0001f);\n"
    "            float c_att = clamp((ct - cone_p.y) / span, 0.0f, 1.0f);\n"
    "            atten = d_att * c_att;\n"
    "        } else {\n"
    "            atten = d_att;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0f) return float3(0.0f);\n"
    "    float ndl = max(dot(nn, lvec), 0.0f);\n"
    "    float spec = 0.0f;\n"
    "    if (ndl > 0.0f && mat_spec > 0.0f) {\n"
    "        float3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        float3 hn = (hl > 1e-8f) ? (hv / hl) : float3(0.0f);\n"
    "        float ndh = max(dot(nn, hn), 0.0f);\n"
    "        if (ndh > 0.0f) spec = pow(ndh, shininess) * mat_spec;\n"
    "    }\n"
    "    return (base_rgb * diff_factor * ndl + spec_tint * spec) * color_int.xyz * (color_int.w * atten);\n"
    "}\n"
    "\n"
    "vertex Varyings fletch_vs(\n"
    "    uint vid [[vertex_id]],\n"
    "    device const FletchVertex2D *verts [[buffer(0)]],\n"
    "    constant FletchUniforms &u [[buffer(1)]]\n"
    ") {\n"
    "    FletchVertex2D v = verts[vid];\n"
    "    Varyings out;\n"
    "    float nx = (v.px / u.viewport_w) * 2.0f - 1.0f;\n"
    "    float ny = 1.0f - (v.py / u.viewport_h) * 2.0f;\n"
    "    out.position = float4(nx, ny, 0.0f, 1.0f);\n"
    "    out.uv = float2(v.u, v.v);\n"
    "    out.color = float4(float(v.r), float(v.g), float(v.b), float(v.a)) * (1.0f / 255.0f);\n"
    "    return out;\n"
    "}\n"
    "\n"
    "vertex Varyings fletch_vs_3d(\n"
    "    uint vid [[vertex_id]],\n"
    "    device const FletchVertex3D *verts [[buffer(0)]],\n"
    "    constant FletchUniforms3D &u [[buffer(1)]]\n"
    ") {\n"
    "    FletchVertex3D v = verts[vid];\n"
    "    float4x4 mvp = float4x4(\n"
    "        float4(u.mvp[0], u.mvp[1], u.mvp[2], u.mvp[3]),\n"
    "        float4(u.mvp[4], u.mvp[5], u.mvp[6], u.mvp[7]),\n"
    "        float4(u.mvp[8], u.mvp[9], u.mvp[10], u.mvp[11]),\n"
    "        float4(u.mvp[12], u.mvp[13], u.mvp[14], u.mvp[15])\n"
    "    );\n"
    "    Varyings out;\n"
    "    float3 wpos = float3(v.px, v.py, v.pz);\n"
    "    out.position = mvp * float4(wpos, 1.0f);\n"
    "    out.uv = float2(v.u, v.v);\n"
    "    float3 n = float3(v.nx, v.ny, v.nz);\n"
    "    float nlen = length(n);\n"
    "    float3 nn = (nlen > 1e-8f) ? (n / nlen) : float3(0.0f);\n"
    "    float3 vd = u.camera_pos.xyz - wpos;\n"
    "    float vlen = length(vd);\n"
    "    float3 vdir = (vlen > 1e-8f) ? (vd / vlen) : float3(0.0f);\n"
    "    float3 base_rgb = (float3(float(v.r), float(v.g), float(v.b)) * (1.0f / 255.0f)) * u.mat_albedo.xyz;\n"
    "    float base_a = (float(v.a) * (1.0f / 255.0f)) * u.mat_albedo.w;\n"
    "    float metal = clamp(u.mat_pbr.x, 0.0f, 1.0f);\n"
    "    float smooth = clamp(1.0f - u.mat_pbr.y, 0.0f, 1.0f);\n"
    "    float shininess = 4.0f + 124.0f * smooth * smooth;\n"
    "    float diff_factor = 1.0f - 0.5f * metal;\n"
    "    float3 spec_tint = float3(1.0f) + (base_rgb - float3(1.0f)) * metal;\n"
    "    float3 lit = base_rgb * (u.ambient.xyz * u.ambient.w);\n"
    "    lit += fletch_eval_light(wpos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, u.mat_pbr.z, u.l0_pos_kind, u.l0_dir_range, u.l0_color_int, u.l0_cone);\n"
    "    lit += fletch_eval_light(wpos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, u.mat_pbr.z, u.l1_pos_kind, u.l1_dir_range, u.l1_color_int, u.l1_cone);\n"
    "    lit += fletch_eval_light(wpos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, u.mat_pbr.z, u.l2_pos_kind, u.l2_dir_range, u.l2_color_int, u.l2_cone);\n"
    "    lit += fletch_eval_light(wpos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, u.mat_pbr.z, u.l3_pos_kind, u.l3_dir_range, u.l3_color_int, u.l3_cone);\n"
    "    lit += u.mat_emissive.xyz * u.mat_pbr.w;\n"
    "    out.color = float4(clamp(lit, 0.0f, 1.0f), clamp(base_a, 0.0f, 1.0f));\n"
    "    return out;\n"
    "}\n"
    "\n"
    "fragment float4 fletch_fs(\n"
    "    Varyings in [[stage_in]],\n"
    "    texture2d<float> tex [[texture(0)]],\n"
    "    sampler s [[sampler(0)]]\n"
    ") {\n"
    "    return tex.sample(s, in.uv) * in.color;\n"
    "}\n"
    "\n"
    "static inline Varyings3D fletch_shade_3d_vert(\n"
    "    float3 wpos,\n"
    "    float3 n,\n"
    "    float2 uv,\n"
    "    float4 vcol,\n"
    "    constant FletchUniforms3D &u,\n"
    "    constant FletchEnvShadowUniforms &env,\n"
    "    constant FletchExt3DUniforms &ext\n"
    ") {\n"
    "    float4x4 mvp = float4x4(\n"
    "        float4(u.mvp[0], u.mvp[1], u.mvp[2], u.mvp[3]),\n"
    "        float4(u.mvp[4], u.mvp[5], u.mvp[6], u.mvp[7]),\n"
    "        float4(u.mvp[8], u.mvp[9], u.mvp[10], u.mvp[11]),\n"
    "        float4(u.mvp[12], u.mvp[13], u.mvp[14], u.mvp[15])\n"
    "    );\n"
    "    Varyings3D out;\n"
    "    out.position = mvp * float4(wpos, 1.0f);\n"
    "    out.wpos = wpos;\n"
    "    float nlen = length(n);\n"
    "    float3 nn = (nlen > 1e-8f) ? (n / nlen) : float3(0.0f);\n"
    "    out.wnrm = nn;\n"
    "    out.uv = uv;\n"
    "    float3 vd = u.camera_pos.xyz - wpos;\n"
    "    float vlen = length(vd);\n"
    "    float3 vdir = (vlen > 1e-8f) ? (vd / vlen) : float3(0.0f);\n"
    "    float3 base_rgb = vcol.xyz * u.mat_albedo.xyz;\n"
    "    float base_a = vcol.w * u.mat_albedo.w;\n"
    "    float metal = clamp(u.mat_pbr.x, 0.0f, 1.0f);\n"
    "    float smooth = clamp(1.0f - u.mat_pbr.y, 0.0f, 1.0f);\n"
    "    float shininess = 4.0f + 124.0f * smooth * smooth;\n"
    "    float diff_factor = 1.0f - 0.5f * metal;\n"
    "    float3 spec_tint = float3(1.0f) + (base_rgb - float3(1.0f)) * metal;\n"
    "    int vs_pbr_flags = int(u.camera_pos.w + 0.5f);\n"
    "    if (vs_pbr_flags != 0 || fletch_ext_is_active(ext)) {\n"
    "        out.other = float3(0.0f);\n"
    "        out.dir0 = float3(0.0f);\n"
    "    } else {\n"
    "        float3 other = base_rgb * (u.ambient.xyz * u.ambient.w);\n"
    "        float3 dir0 = fletch_eval_light(wpos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, u.mat_pbr.z, u.l0_pos_kind, u.l0_dir_range, u.l0_color_int, u.l0_cone);\n"
    "        other += fletch_eval_light(wpos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, u.mat_pbr.z, u.l1_pos_kind, u.l1_dir_range, u.l1_color_int, u.l1_cone);\n"
    "        other += fletch_eval_light(wpos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, u.mat_pbr.z, u.l2_pos_kind, u.l2_dir_range, u.l2_color_int, u.l2_cone);\n"
    "        other += fletch_eval_light(wpos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, u.mat_pbr.z, u.l3_pos_kind, u.l3_dir_range, u.l3_color_int, u.l3_cone);\n"
    "        other += u.mat_emissive.xyz * u.mat_pbr.w;\n"
    "        if (env.shadow_params.x < 0.5f) {\n"
    "            float3 sum = other + dir0;\n"
    "            float v_max = (u.l3_cone.w > 0.5f) ? 65504.0f : 1.0f;\n"
    "            out.other = (env.sky_zenith.w > 0.5f && env.sky_horizon.w > 0.0f) ? sum : clamp(sum, 0.0f, v_max);\n"
    "            out.dir0 = float3(0.0f);\n"
    "        } else {\n"
    "            out.other = other;\n"
    "            out.dir0 = dir0;\n"
    "        }\n"
    "    }\n"
    "    out.base_rgb = base_rgb;\n"
    "    out.alpha = clamp(base_a, 0.0f, 1.0f);\n"
    "    return out;\n"
    "}\n"
    "\n"
    "vertex Varyings3D fletch_vs_3d_env(\n"
    "    uint vid [[vertex_id]],\n"
    "    device const FletchVertex3D *verts [[buffer(0)]],\n"
    "    constant FletchUniforms3D &u [[buffer(1)]],\n"
    "    constant FletchEnvShadowUniforms &env [[buffer(3)]],\n"
    "    constant FletchExt3DUniforms &ext [[buffer(4)]]\n"
    ") {\n"
    "    FletchVertex3D v = verts[vid];\n"
    "    float4 vcol = float4(float(v.r), float(v.g), float(v.b), float(v.a)) * (1.0f / 255.0f);\n"
    "    return fletch_shade_3d_vert(float3(v.px, v.py, v.pz), float3(v.nx, v.ny, v.nz), float2(v.u, v.v), vcol, u, env, ext);\n"
    "}\n"
    "\n"
    "vertex Varyings3D fletch_vs_3d_inst(\n"
    "    uint vid [[vertex_id]],\n"
    "    uint iid [[instance_id]],\n"
    "    device const FletchVertex3D *verts [[buffer(0)]],\n"
    "    constant FletchUniforms3D &u [[buffer(1)]],\n"
    "    device const FletchInstance3D *insts [[buffer(2)]],\n"
    "    constant FletchEnvShadowUniforms &env [[buffer(3)]],\n"
    "    constant FletchExt3DUniforms &ext [[buffer(4)]]\n"
    ") {\n"
    "    FletchVertex3D v = verts[vid];\n"
    "    FletchInstance3D ins = insts[iid];\n"
    "    float4x4 mod = float4x4(\n"
    "        float4(ins.model[0], ins.model[1], ins.model[2], ins.model[3]),\n"
    "        float4(ins.model[4], ins.model[5], ins.model[6], ins.model[7]),\n"
    "        float4(ins.model[8], ins.model[9], ins.model[10], ins.model[11]),\n"
    "        float4(ins.model[12], ins.model[13], ins.model[14], ins.model[15])\n"
    "    );\n"
    "    float3 wpos = (mod * float4(v.px, v.py, v.pz, 1.0f)).xyz;\n"
    "    float3 wn = (mod * float4(v.nx, v.ny, v.nz, 0.0f)).xyz;\n"
    "    float4 vcol = (float4(float(v.r), float(v.g), float(v.b), float(v.a)) * (1.0f / 255.0f)) * ins.tint;\n"
    "    return fletch_shade_3d_vert(wpos, wn, float2(v.u, v.v), vcol, u, env, ext);\n"
    "}\n"
    "\n"
    "fragment float4 fletch_fs_3d(\n"
    "    Varyings3D in [[stage_in]],\n"
    "    texture2d<float> tex [[texture(0)]],\n"
    "    depth2d<float> shadow_tex [[texture(1)]],\n"
    "    texture2d<float> normal_tex [[texture(2)]],\n"
    "    texture2d<float> mr_tex [[texture(3)]],\n"
    "    texture2d<float> em_tex [[texture(4)]],\n"
    "    sampler s [[sampler(0)]],\n"
    "    sampler s_norm [[sampler(1)]],\n"
    "    sampler s_mr [[sampler(2)]],\n"
    "    sampler s_em [[sampler(3)]],\n"
    "    constant FletchEnvShadowUniforms &env [[buffer(0)]],\n"
    "    constant FletchUniforms3D &u [[buffer(1)]],\n"
    "    constant FletchExt3DUniforms &ext [[buffer(2)]]\n"
    ") {\n"
    "    float sh = 1.0f;\n"
    "    if (env.shadow_params.x > 0.5f) {\n"
    "        bool use_csm = ext.csm_params.x > 0.5f;\n"
    "        float cam_dist = length(in.wpos - u.camera_pos.xyz);\n"
    "        bool use_c1 = use_csm && (cam_dist > ext.csm_params.y);\n"
    "        float4x4 lvp = use_c1 ? float4x4(\n"
    "            float4(ext.light_vp1[0], ext.light_vp1[1], ext.light_vp1[2], ext.light_vp1[3]),\n"
    "            float4(ext.light_vp1[4], ext.light_vp1[5], ext.light_vp1[6], ext.light_vp1[7]),\n"
    "            float4(ext.light_vp1[8], ext.light_vp1[9], ext.light_vp1[10], ext.light_vp1[11]),\n"
    "            float4(ext.light_vp1[12], ext.light_vp1[13], ext.light_vp1[14], ext.light_vp1[15])\n"
    "        ) : float4x4(\n"
    "            float4(env.light_vp[0], env.light_vp[1], env.light_vp[2], env.light_vp[3]),\n"
    "            float4(env.light_vp[4], env.light_vp[5], env.light_vp[6], env.light_vp[7]),\n"
    "            float4(env.light_vp[8], env.light_vp[9], env.light_vp[10], env.light_vp[11]),\n"
    "            float4(env.light_vp[12], env.light_vp[13], env.light_vp[14], env.light_vp[15])\n"
    "        );\n"
    "        float4 lc = lvp * float4(in.wpos, 1.0f);\n"
    "        if (lc.w > 1e-6f) {\n"
    "            float3 ndc = lc.xyz / lc.w;\n"
    "            float ux_loc = ndc.x * 0.5f + 0.5f;\n"
    "            float uvy = 0.5f - ndc.y * 0.5f;\n"
    "            if (ndc.z >= 0.0f && ndc.z <= 1.0f && ux_loc >= 0.0f && ux_loc <= 1.0f && uvy >= 0.0f && uvy <= 1.0f) {\n"
    "                constexpr sampler sh_s(coord::normalized, address::clamp_to_edge, filter::nearest);\n"
    "                float inv_sz = env.shadow_params.w;\n"
    "                float bias = use_c1 ? ext.csm_params.w : env.shadow_params.y;\n"
    "                float half_tx = use_csm ? (0.25f * inv_sz) : (0.5f * inv_sz);\n"
    "                float u_min = use_csm ? (use_c1 ? (0.5f + half_tx) : half_tx) : half_tx;\n"
    "                float u_max = use_csm ? (use_c1 ? (1.0f - half_tx) : (0.5f - half_tx)) : (1.0f - half_tx);\n"
    "                float uvx = use_csm ? ((use_c1 ? 0.5f : 0.0f) + ux_loc * 0.5f) : ux_loc;\n"
    "                float u_scale = use_csm ? 0.5f : 1.0f;\n"
    "                if (ext.csm_params.z > 0.0f) {\n"
    "                    float h = fract(sin(in.wpos.x * 12.9898f + in.wpos.z * 78.233f) * 43758.5453f);\n"
    "                    float rot = h * 6.2831853f;\n"
    "                    float sr = ext.csm_params.z * inv_sz;\n"
    "                    float bsum = 0.0f; float bcnt = 0.0f;\n"
    "                    for (int bi = 0; bi < 8; bi++) {\n"
    "                        float2 off = fletch_vogel(bi, 8, rot);\n"
    "                        float md = shadow_tex.sample(sh_s, float2(clamp(uvx + off.x * sr * u_scale, u_min, u_max), clamp(uvy + off.y * sr, 0.0f, 1.0f)));\n"
    "                        if (ndc.z - bias > md) { bsum += md; bcnt += 1.0f; }\n"
    "                    }\n"
    "                    if (bcnt > 0.0f) {\n"
    "                        float avgb = bsum / bcnt;\n"
    "                        float pen = clamp((ndc.z - avgb) / max(avgb, 0.02f), 0.15f, 1.5f) * ext.csm_params.z * inv_sz;\n"
    "                        float occ = 0.0f;\n"
    "                        for (int pi = 0; pi < 16; pi++) {\n"
    "                            float2 off = fletch_vogel(pi, 16, rot);\n"
    "                            float md = shadow_tex.sample(sh_s, float2(clamp(uvx + off.x * pen * u_scale, u_min, u_max), clamp(uvy + off.y * pen, 0.0f, 1.0f)));\n"
    "                            if (ndc.z - bias > md) occ += 1.0f;\n"
    "                        }\n"
    "                        sh = 1.0f - (occ / 16.0f) * env.shadow_params.z;\n"
    "                    }\n"
    "                } else {\n"
    "                    float occ = 0.0f;\n"
    "                    for (int dy = -1; dy <= 1; dy++) {\n"
    "                        for (int dx = -1; dx <= 1; dx++) {\n"
    "                            float su = clamp(uvx + float(dx) * inv_sz * u_scale, u_min, u_max);\n"
    "                            float md = shadow_tex.sample(sh_s, float2(su, clamp(uvy + float(dy) * inv_sz, 0.0f, 1.0f)));\n"
    "                            if (ndc.z - bias > md) occ += 1.0f;\n"
    "                        }\n"
    "                    }\n"
    "                    sh = 1.0f - (occ / 9.0f) * env.shadow_params.z;\n"
    "                }\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "    float max_rgb = (u.l3_cone.w > 0.5f) ? 65504.0f : 1.0f;\n"
    "    int pbr_flags = int(u.camera_pos.w + 0.5f);\n"
    "    bool ext_on = fletch_ext_is_active(ext);\n"
    "    bool ggx_on = ext.pbr_ext.x > 0.5f || ext.pbr_ext.y > 0.0f || ext.pbr_ext.w > 0.0f;\n"
    "    if (pbr_flags != 0 || ext_on) {\n"
    "        float4 alb = tex.sample(s, in.uv);\n"
    "        float3 base_rgb = (ggx_on ? fletch_srgb_to_linear3(in.base_rgb) : in.base_rgb) * alb.xyz;\n"
    "        float nlen = length(in.wnrm);\n"
    "        float3 nn = (nlen > 1e-8f) ? (in.wnrm / nlen) : float3(0.0f, 1.0f, 0.0f);\n"
    "        if ((pbr_flags & 1) != 0) {\n"
    "            float3 dp1 = dfdx(in.wpos);\n"
    "            float3 dp2 = dfdy(in.wpos);\n"
    "            float2 duv1 = dfdx(in.uv);\n"
    "            float2 duv2 = dfdy(in.uv);\n"
    "            float det = duv1.x * duv2.y - duv2.x * duv1.y;\n"
    "            float3 t = float3(0.0f);\n"
    "            float3 b = float3(0.0f);\n"
    "            if (abs(det) > 1e-8f) {\n"
    "                float inv_d = 1.0f / det;\n"
    "                float3 tr = (dp1 * duv2.y - dp2 * duv1.y) * inv_d;\n"
    "                float3 br = (dp2 * duv1.x - dp1 * duv2.x) * inv_d;\n"
    "                t = tr - nn * dot(nn, tr);\n"
    "                b = br - nn * dot(nn, br);\n"
    "                float tl = length(t);\n"
    "                float bl = length(b);\n"
    "                t = (tl > 1e-8f) ? (t / tl) : float3(0.0f);\n"
    "                b = (bl > 1e-8f) ? (b / bl) : float3(0.0f);\n"
    "            }\n"
    "            if (dot(t, t) <= 1e-8f || dot(b, b) <= 1e-8f) {\n"
    "                float3 up = (abs(nn.y) < 0.999f) ? float3(0.0f, 1.0f, 0.0f) : float3(1.0f, 0.0f, 0.0f);\n"
    "                t = normalize(cross(up, nn));\n"
    "                b = cross(nn, t);\n"
    "            }\n"
    "            float3 nm = normal_tex.sample(s_norm, in.uv).xyz * 2.0f - 1.0f;\n"
    "            nm.xy *= u.mat_emissive.w;\n"
    "            float ml = length(nm);\n"
    "            nm = (ml > 1e-8f) ? (nm / ml) : float3(0.0f, 0.0f, 1.0f);\n"
    "            float3 pn = t * nm.x + b * nm.y + nn * nm.z;\n"
    "            float pl = length(pn);\n"
    "            if (pl > 1e-8f) nn = pn / pl;\n"
    "        }\n"
    "        float eff_metal = clamp(u.mat_pbr.x, 0.0f, 1.0f);\n"
    "        float eff_rough = clamp(u.mat_pbr.y, 0.04f, 1.0f);\n"
    "        float ao = 1.0f;\n"
    "        if ((pbr_flags & 2) != 0) {\n"
    "            float3 mr = mr_tex.sample(s_mr, in.uv).xyz;\n"
    "            if ((pbr_flags & 8) != 0) {\n"
    "                ao = 1.0f + (mr.x - 1.0f) * clamp(u.l3_cone.z, 0.0f, 1.0f);\n"
    "            }\n"
    "            eff_rough = clamp(u.mat_pbr.y * mr.y, 0.04f, 1.0f);\n"
    "            eff_metal = clamp(u.mat_pbr.x * mr.z, 0.0f, 1.0f);\n"
    "        }\n"
    "        float sm = clamp(1.0f - eff_rough, 0.0f, 1.0f);\n"
    "        float shininess = 4.0f + 124.0f * sm * sm;\n"
    "        float diff_f = 1.0f - 0.5f * eff_metal;\n"
    "        float3 spec_tint = float3(1.0f) + (base_rgb - float3(1.0f)) * eff_metal;\n"
    "        float3 vd = u.camera_pos.xyz - in.wpos;\n"
    "        float vl = length(vd);\n"
    "        float3 vdir = (vl > 1e-8f) ? (vd / vl) : float3(0.0f, 0.0f, 1.0f);\n"
    "        float3 lit = base_rgb * (u.ambient.xyz * u.ambient.w * ao);\n"
    "        int ecnt = min(int(ext.extra_meta.x + 0.5f), 12);\n"
    "        if (ggx_on) {\n"
    "            lit += fletch_eval_ggx_light(in.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, ext, u.l0_pos_kind, u.l0_dir_range, u.l0_color_int, u.l0_cone) * sh;\n"
    "            lit += fletch_eval_ggx_light(in.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, ext, u.l1_pos_kind, u.l1_dir_range, u.l1_color_int, u.l1_cone);\n"
    "            lit += fletch_eval_ggx_light(in.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, ext, u.l2_pos_kind, u.l2_dir_range, u.l2_color_int, u.l2_cone);\n"
    "            lit += fletch_eval_ggx_light(in.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, ext, u.l3_pos_kind, u.l3_dir_range, u.l3_color_int, u.l3_cone);\n"
    "            for (int ei = 0; ei < ecnt; ei++) {\n"
    "                lit += fletch_eval_ggx_light(in.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, ext, ext.extra_lights[ei*4], ext.extra_lights[ei*4+1], ext.extra_lights[ei*4+2], ext.extra_lights[ei*4+3]);\n"
    "            }\n"
    "        } else {\n"
    "            lit += fletch_eval_light(in.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, u.l0_pos_kind, u.l0_dir_range, u.l0_color_int, u.l0_cone) * sh;\n"
    "            lit += fletch_eval_light(in.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, u.l1_pos_kind, u.l1_dir_range, u.l1_color_int, u.l1_cone);\n"
    "            lit += fletch_eval_light(in.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, u.l2_pos_kind, u.l2_dir_range, u.l2_color_int, u.l2_cone);\n"
    "            lit += fletch_eval_light(in.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, u.l3_pos_kind, u.l3_dir_range, u.l3_color_int, u.l3_cone);\n"
    "            for (int ei = 0; ei < ecnt; ei++) {\n"
    "                lit += fletch_eval_light(in.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, u.mat_pbr.z, ext.extra_lights[ei*4], ext.extra_lights[ei*4+1], ext.extra_lights[ei*4+2], ext.extra_lights[ei*4+3]);\n"
    "            }\n"
    "        }\n"
    "        if (env.sky_zenith.w > 0.5f && env.sky_horizon.w > 0.0f) {\n"
    "            float3 hemi = fletch_eval_sky_rgb(nn, env, max_rgb);\n"
    "            float3 refl = nn * (2.0f * dot(nn, vdir)) - vdir;\n"
    "            float3 env_s = fletch_eval_sky_rgb(refl, env, max_rgb);\n"
    "            float cc_boost = (ext.pbr_ext.y > 0.0f) ? (ext.pbr_ext.y * (1.0f - ext.pbr_ext.z) * 0.5f) : 0.0f;\n"
    "            float sw = (0.25f + 0.75f * eff_metal) * sm + cc_boost;\n"
    "            lit += (base_rgb * hemi * 0.5f * ao + env_s * sw) * env.sky_horizon.w;\n"
    "        }\n"
    "        float3 em = (ggx_on ? fletch_srgb_to_linear3(u.mat_emissive.xyz) : u.mat_emissive.xyz) * u.mat_pbr.w;\n"
    "        if ((pbr_flags & 4) != 0) {\n"
    "            em *= em_tex.sample(s_em, in.uv).xyz;\n"
    "        }\n"
    "        lit += em;\n"
    "        lit = fletch_apply_fog(lit, in.wpos, u.camera_pos.xyz, ext, env, max_rgb);\n"
    "        float4 out_pbr = float4(clamp(lit, 0.0f, max_rgb), clamp(in.alpha * alb.w, 0.0f, 1.0f));\n"
    "        if (out_pbr.a <= 0.0f) discard_fragment();\n"
    "        return out_pbr;\n"
    "    }\n"
    "    float3 lit = in.other + in.dir0 * sh;\n"
    "    if (env.sky_zenith.w > 0.5f && env.sky_horizon.w > 0.0f) {\n"
    "        float nlen = length(in.wnrm);\n"
    "        float3 wn = (nlen > 1e-8f) ? (in.wnrm / nlen) : float3(0.0f, 1.0f, 0.0f);\n"
    "        float3 hemi = fletch_eval_sky_rgb(wn, env, max_rgb);\n"
    "        float3 vd = u.camera_pos.xyz - in.wpos;\n"
    "        float vl = length(vd);\n"
    "        float3 vdir = (vl > 1e-8f) ? (vd / vl) : float3(0.0f, 0.0f, 1.0f);\n"
    "        float3 refl = wn * (2.0f * dot(wn, vdir)) - vdir;\n"
    "        float3 env_s = fletch_eval_sky_rgb(refl, env, max_rgb);\n"
    "        float metal = clamp(u.mat_pbr.x, 0.0f, 1.0f);\n"
    "        float smooth = clamp(1.0f - u.mat_pbr.y, 0.0f, 1.0f);\n"
    "        float spec_w = (0.25f + 0.75f * metal) * smooth;\n"
    "        lit += (in.base_rgb * hemi * 0.5f + env_s * spec_w) * env.sky_horizon.w;\n"
    "    }\n"
    "    float4 out_col = tex.sample(s, in.uv) * float4(clamp(lit, 0.0f, max_rgb), in.alpha);\n"
    "    if (out_col.a <= 0.0f) discard_fragment();\n"
    "    return out_col;\n"
    "}\n"
    "\n"
    "vertex float4 fletch_vs_shadow(\n"
    "    uint vid [[vertex_id]],\n"
    "    device const FletchVertex3D *verts [[buffer(0)]],\n"
    "    constant FletchEnvShadowUniforms &env [[buffer(1)]]\n"
    ") {\n"
    "    FletchVertex3D v = verts[vid];\n"
    "    float4x4 lvp = float4x4(\n"
    "        float4(env.light_vp[0], env.light_vp[1], env.light_vp[2], env.light_vp[3]),\n"
    "        float4(env.light_vp[4], env.light_vp[5], env.light_vp[6], env.light_vp[7]),\n"
    "        float4(env.light_vp[8], env.light_vp[9], env.light_vp[10], env.light_vp[11]),\n"
    "        float4(env.light_vp[12], env.light_vp[13], env.light_vp[14], env.light_vp[15])\n"
    "    );\n"
    "    return lvp * float4(v.px, v.py, v.pz, 1.0f);\n"
    "}\n"
    "\n"
    "vertex float4 fletch_vs_shadow_inst(\n"
    "    uint vid [[vertex_id]],\n"
    "    uint iid [[instance_id]],\n"
    "    device const FletchVertex3D *verts [[buffer(0)]],\n"
    "    constant FletchEnvShadowUniforms &env [[buffer(1)]],\n"
    "    device const FletchInstance3D *insts [[buffer(2)]]\n"
    ") {\n"
    "    FletchVertex3D v = verts[vid];\n"
    "    FletchInstance3D ins = insts[iid];\n"
    "    float4x4 mod = float4x4(\n"
    "        float4(ins.model[0], ins.model[1], ins.model[2], ins.model[3]),\n"
    "        float4(ins.model[4], ins.model[5], ins.model[6], ins.model[7]),\n"
    "        float4(ins.model[8], ins.model[9], ins.model[10], ins.model[11]),\n"
    "        float4(ins.model[12], ins.model[13], ins.model[14], ins.model[15])\n"
    "    );\n"
    "    float4x4 lvp = float4x4(\n"
    "        float4(env.light_vp[0], env.light_vp[1], env.light_vp[2], env.light_vp[3]),\n"
    "        float4(env.light_vp[4], env.light_vp[5], env.light_vp[6], env.light_vp[7]),\n"
    "        float4(env.light_vp[8], env.light_vp[9], env.light_vp[10], env.light_vp[11]),\n"
    "        float4(env.light_vp[12], env.light_vp[13], env.light_vp[14], env.light_vp[15])\n"
    "    );\n"
    "    return lvp * (mod * float4(v.px, v.py, v.pz, 1.0f));\n"
    "}\n"
    "\n"
    "vertex VaryingsSky fletch_vs_skybox(uint vid [[vertex_id]]) {\n"
    "    float x = (vid == 1u) ? 3.0f : -1.0f;\n"
    "    float y = (vid == 2u) ? 3.0f : -1.0f;\n"
    "    VaryingsSky out;\n"
    "    out.position = float4(x, y, 1.0f, 1.0f);\n"
    "    out.ndc = float2(x, y);\n"
    "    return out;\n"
    "}\n"
    "\n"
    "fragment float4 fletch_fs_skybox(\n"
    "    VaryingsSky in [[stage_in]],\n"
    "    constant FletchSkyboxUniforms &su [[buffer(0)]],\n"
    "    constant FletchEnvShadowUniforms &env [[buffer(1)]]\n"
    ") {\n"
    "    float4x4 inv_vp = float4x4(\n"
    "        float4(su.inv_vp[0], su.inv_vp[1], su.inv_vp[2], su.inv_vp[3]),\n"
    "        float4(su.inv_vp[4], su.inv_vp[5], su.inv_vp[6], su.inv_vp[7]),\n"
    "        float4(su.inv_vp[8], su.inv_vp[9], su.inv_vp[10], su.inv_vp[11]),\n"
    "        float4(su.inv_vp[12], su.inv_vp[13], su.inv_vp[14], su.inv_vp[15])\n"
    "    );\n"
    "    float4 far_h = inv_vp * float4(in.ndc.x, in.ndc.y, 1.0f, 1.0f);\n"
    "    float3 far_p = (abs(far_h.w) > 1e-6f) ? (far_h.xyz / far_h.w) : float3(0.0f, 1.0f, 0.0f);\n"
    "    float3 dir = far_p - su.cam_pos.xyz;\n"
    "    float sky_max = (su.cam_pos.w > 1.5f) ? 65504.0f : 1.0f;\n"
    "    return float4(fletch_eval_sky_rgb(dir, env, sky_max), 1.0f);\n"
    "}\n";

static int32_t map_mac_keycode(unsigned short keycode) {
    switch (keycode) {
        case 0: return 0;     // A
        case 11: return 1;    // B
        case 8: return 2;     // C
        case 2: return 3;     // D
        case 14: return 4;    // E
        case 3: return 5;     // F
        case 5: return 6;     // G
        case 4: return 7;     // H
        case 34: return 8;    // I
        case 38: return 9;    // J
        case 40: return 10;   // K
        case 37: return 11;   // L
        case 46: return 12;   // M
        case 45: return 13;   // N
        case 31: return 14;   // O
        case 35: return 15;   // P
        case 12: return 16;   // Q
        case 15: return 17;   // R
        case 1: return 18;    // S
        case 17: return 19;   // T
        case 32: return 20;   // U
        case 9: return 21;    // V
        case 13: return 22;   // W
        case 7: return 23;    // X
        case 16: return 24;   // Y
        case 6: return 25;    // Z
        case 29: return 26;   // 0
        case 18: return 27;   // 1
        case 19: return 28;   // 2
        case 20: return 29;   // 3
        case 21: return 30;   // 4
        case 23: return 31;   // 5
        case 22: return 32;   // 6
        case 26: return 33;   // 7
        case 28: return 34;   // 8
        case 25: return 35;   // 9
        case 126: return 36;  // Up
        case 125: return 37;  // Down
        case 123: return 38;  // Left
        case 124: return 39;  // Right
        case 49: return 40;   // Space
        case 36: return 41;   // Enter
        case 53: return 42;   // Escape
        case 48: return 43;   // Tab
        case 51: return 44;   // Backspace
        case 117: return 45;  // Delete
        case 56: return 46;   // LeftShift
        case 60: return 47;   // RightShift
        case 59: return 48;   // LeftControl
        case 62: return 49;   // RightControl
        case 58: return 50;   // LeftAlt
        case 61: return 51;   // RightAlt
        case 55: return 52;   // LeftSuper
        case 54: return 53;   // RightSuper
        case 122: return 54;  // F1
        case 120: return 55;  // F2
        case 99: return 56;   // F3
        case 118: return 57;  // F4
        case 96: return 58;   // F5
        case 97: return 59;   // F6
        case 98: return 60;   // F7
        case 100: return 61;  // F8
        case 101: return 62;  // F9
        case 109: return 63;  // F10
        case 103: return 64;  // F11
        case 111: return 65;  // F12
        case 115: return 66;  // Home
        case 119: return 67;  // End
        case 116: return 68;  // PageUp
        case 121: return 69;  // PageDown
        case 114: return 70;  // Insert (Help)
        case 27:  return 71;  // Minus
        case 24:  return 72;  // Equal
        case 33:  return 73;  // LeftBracket
        case 30:  return 74;  // RightBracket
        case 42:  return 75;  // Backslash
        case 41:  return 76;  // Semicolon
        case 39:  return 77;  // Apostrophe
        case 43:  return 78;  // Comma
        case 47:  return 79;  // Period
        case 44:  return 80;  // Slash
        case 50:  return 81;  // Grave
        default: return -1;
    }
}

typedef struct FletchTexSlot {
    __strong id<MTLTexture> tex;
    uint32_t gen;
    uint32_t alive;
    uint32_t width;
    uint32_t height;
    uint8_t filter; // 0=Point, 1=Bilinear, 2=Trilinear
    uint8_t wrap;   // 0=Clamp, 1=Repeat
    uint8_t aniso;  // 0..4 => 1,2,4,8,16x
    uint8_t rt_owned;
    uint8_t is_depth;
    uint8_t is_compressed;
} FletchTexSlot;

typedef struct FletchMeshSlot {
    __strong id<MTLBuffer> vbuf;
    __strong id<MTLBuffer> ibuf;
    uint32_t vertCount;
    uint32_t indexCount;
    uint32_t gen;
    uint32_t alive;
} FletchMeshSlot;

typedef struct FletchRtSlot {
    __strong id<MTLTexture> depthTex;
    __strong id<MTLTexture> msaaColorTex;
    __strong id<MTLTexture> msaaDepthTex;
    uint32_t msaaSamples;
    uint32_t tex_slot;
    uint32_t tex_gen;
    uint32_t depth_tex_slot;
    uint32_t depth_tex_gen;
    uint8_t hdr;
    uint8_t pad_rt0;
    uint8_t pad_rt1;
    uint8_t pad_rt2;
    uint32_t gen;
    uint32_t alive;
    uint32_t width;
    uint32_t height;
    BOOL pendingClear;
    BOOL pendingDepthClear;
    MTLClearColor clearColor;
} FletchRtSlot;

typedef struct FletchShaderSlot {
    __strong id<MTLRenderPipelineState> pso[3][4];
    __strong id<MTLRenderPipelineState> psoMsaa[4];
    __strong id<MTLRenderPipelineState> psoMsaaHdr[4];
    uint32_t gen;
    uint32_t alive;
} FletchShaderSlot;

typedef struct FletchShader3DSlot {
    __strong id<MTLRenderPipelineState> pso[3][4];
    __strong id<MTLRenderPipelineState> psoInst[3][4];
    __strong id<MTLRenderPipelineState> psoMsaa[4];
    __strong id<MTLRenderPipelineState> psoInstMsaa[4];
    __strong id<MTLRenderPipelineState> psoMsaaHdr[4];
    __strong id<MTLRenderPipelineState> psoInstMsaaHdr[4];
    __strong id<MTLRenderPipelineState> psoShadow;
    __strong id<MTLRenderPipelineState> psoShadowInst;
    uint32_t gen;
    uint32_t alive;
} FletchShader3DSlot;

@interface FletchMacCtx : NSObject <NSWindowDelegate> {
@public
    id<MTLDevice> device;
    id<MTLCommandQueue> queue;
    id<MTLRenderPipelineState> pipeline2d[3][4];
    id<MTLRenderPipelineState> pipeline3d[3][4];
    id<MTLRenderPipelineState> pipeline3dInst[3][4];
    id<MTLRenderPipelineState> pipeline2dMsaa[4];
    id<MTLRenderPipelineState> pipeline3dMsaa[4];
    id<MTLRenderPipelineState> pipeline3dInstMsaa[4];
    id<MTLRenderPipelineState> pipeline2dMsaaHdr[4];
    id<MTLRenderPipelineState> pipeline3dMsaaHdr[4];
    id<MTLRenderPipelineState> pipeline3dInstMsaaHdr[4];
    id<MTLRenderPipelineState> pipelineShadow;
    id<MTLRenderPipelineState> pipelineShadowInst;
    id<MTLRenderPipelineState> pipelineSkybox[3];
    id<MTLRenderPipelineState> pipelineSkyboxMsaa;
    id<MTLRenderPipelineState> pipelineSkyboxMsaaHdr;
    id<MTLSamplerState> samplers[30];
    id<MTLDepthStencilState> depthState2d;
    id<MTLDepthStencilState> depthState3d;
    id<MTLDepthStencilState> depthStates3d[3][2];
    id<MTLDepthStencilState> depthStateSkybox;
    id<MTLTexture> whiteTex;
    id<MTLTexture> dummyShadowTex;
    id<MTLTexture> shadowTex;
    uint32_t shadowSize;
    BOOL shadowActive;
    BOOL shadowPendingClear;
    BOOL shadowCsm;
    uint32_t shadowCascade;
    FletchEnvShadowUniforms env3d;
    FletchEnvShadowUniforms shadowVp1;
    FletchExt3DUniforms ext3d;
    BOOL customShader3dActive;
    uint32_t customShader3dSlot;
    uint32_t customShader3dGen;
    uint32_t customAuxSlot[8];
    uint32_t customAuxGen[8];
    uint32_t customSceneDepthSlot;
    uint32_t customSceneDepthGen;
    FletchShader3DScene customScene3d;
    uint8_t customParams3d[1024];
    uint32_t pbrNormalSlot;
    uint32_t pbrNormalGen;
    uint32_t pbrMrSlot;
    uint32_t pbrMrGen;
    uint32_t pbrEmSlot;
    uint32_t pbrEmGen;
    id<MTLTexture> offscreenTex;
    id<MTLTexture> depthTex;
    id<MTLCommandBuffer> currentCmdBuf;
    id<MTLCommandBuffer> lastSubmittedCmdBuf;
    id hapticEnginesL[4];
    id hapticEnginesR[4];
    id hapticPlayersL[4];
    id hapticPlayersR[4];
    id hapticControllers[4];
    BOOL hapticUsingDefault[4];
    id<CAMetalDrawable> currentDrawable;
    dispatch_semaphore_t frameSem;
    uint32_t ringIndex;

    NSWindow *window;
    NSView *metalView;
    CAMetalLayer *metalLayer;

    BOOL offscreen;
    BOOL frameOpen;
    BOOL pendingClear;
    BOOL pendingDepthClear;
    BOOL hasSubmitted;
    BOOL semAcquired;
    BOOL cursorHidden;
    BOOL cursorLocked;
    uint32_t cursorId;
    __strong NSCursor *currentCursor;
    uint32_t width;
    uint32_t height;
    float scale;
    uint32_t blendMode;
    uint32_t depthTest3d;
    uint32_t depthWrite3d;
    uint32_t cullMode3d;
    BOOL scissorEnabled;
    int32_t scissorX;
    int32_t scissorY;
    int32_t scissorW;
    int32_t scissorH;
    MTLClearColor clearColor;
    NSEventModifierFlags prevMods;

    id<MTLBuffer> vbuf[FLETCH_RING_SLOTS];
    uint8_t *vbufPtr[FLETCH_RING_SLOTS];
    size_t vbufCap[FLETCH_RING_SLOTS];
    size_t vbufOff[FLETCH_RING_SLOTS];
    id<MTLBuffer> ibuf[FLETCH_RING_SLOTS];
    uint8_t *ibufPtr[FLETCH_RING_SLOTS];
    size_t ibufCap[FLETCH_RING_SLOTS];
    size_t ibufOff[FLETCH_RING_SLOTS];
    id<MTLBuffer> vbuf3d[FLETCH_RING_SLOTS];
    size_t vbuf3dCap[FLETCH_RING_SLOTS];
    size_t vbuf3dOff[FLETCH_RING_SLOTS];
    id<MTLBuffer> ibuf3d[FLETCH_RING_SLOTS];
    size_t ibuf3dCap[FLETCH_RING_SLOTS];
    size_t ibuf3dOff[FLETCH_RING_SLOTS];
    id<MTLBuffer> instBuf[FLETCH_RING_SLOTS];
    size_t instBufCap[FLETCH_RING_SLOTS];
    size_t instBufOff[FLETCH_RING_SLOTS];

    size_t stagedVStart;
    size_t stagedIStart;
    uint32_t stagedVertCount;
    uint32_t stagedIndexCount;
    FletchDrawCmd *stagedCmds;
    size_t stagedCmdLen;
    size_t stagedCmdCap;

    BOOL cam2dActive;
    float cam2dTargetX;
    float cam2dTargetY;
    float cam2dOffsetX;
    float cam2dOffsetY;
    float cam2dZoom;
    float cam2dSin;
    float cam2dCos;

    FletchTexSlot *texSlots;
    size_t texLen;
    size_t texCap;
    uint32_t *texFree;
    size_t texFreeLen;
    size_t texFreeCap;

    FletchMeshSlot *meshSlots;
    size_t meshLen;
    size_t meshCap;
    uint32_t *meshFree;
    size_t meshFreeLen;
    size_t meshFreeCap;

    FletchRtSlot *rtSlots;
    size_t rtLen;
    size_t rtCap;
    uint32_t *rtFree;
    size_t rtFreeLen;
    size_t rtFreeCap;
    int32_t rtStack[4];
    int32_t rtDepth;

    FletchShaderSlot *shaderSlots;
    size_t shaderLen;
    size_t shaderCap;
    uint32_t *shaderFree;
    size_t shaderFreeLen;
    size_t shaderFreeCap;

    FletchShader3DSlot *shader3dSlots;
    size_t shader3dLen;
    size_t shader3dCap;
    uint32_t *shader3dFree;
    size_t shader3dFreeLen;
    size_t shader3dFreeCap;

    FletchMacEvent events[FLETCH_EV_CAP];
    uint32_t evHead;
    uint32_t evTail;
    uint32_t evCount;

    char dropPaths[32][1024];
    uint32_t dropHead;
    uint32_t dropTail;
    uint32_t dropCount;

    char imePreedit[512];
    uint32_t imeCursor;
    uint8_t cmdHeldKeys[82];
}
- (void)pushEventKind:(uint32_t)kind code:(uint32_t)code a:(float)a b:(float)b;
- (void)pushDroppedFile:(const char *)utf8Path;
- (void)syncDrawableMetricsAndEmitResize;
@end

@interface FletchMetalView : NSView <NSTextInputClient> {
@public
    __weak FletchMacCtx *ctx;
    NSTrackingArea *trackingArea;
    NSMutableString *markedText;
    NSRange markedRange;
    NSRange selectedRange;
}
@end

@implementation FletchMacCtx

- (void)pushEventKind:(uint32_t)kind code:(uint32_t)code a:(float)a b:(float)b {
    if (evCount >= FLETCH_EV_CAP) {
        return;
    }
    FletchMacEvent ev;
    ev.kind = kind;
    ev.code = code;
    ev.a = a;
    ev.b = b;
    events[evTail] = ev;
    evTail = (evTail + 1u) % FLETCH_EV_CAP;
    evCount += 1u;
}

- (void)pushDroppedFile:(const char *)utf8Path {
    if (utf8Path == NULL || utf8Path[0] == '\0' || dropCount >= 32u) {
        return;
    }
    size_t n = strnlen(utf8Path, 1023u);
    memcpy(dropPaths[dropTail], utf8Path, n);
    dropPaths[dropTail][n] = '\0';
    dropTail = (dropTail + 1u) % 32u;
    dropCount += 1u;
}

- (BOOL)windowShouldClose:(NSWindow *)sender {
    (void)sender;
    [self pushEventKind:FLETCH_EV_CLOSE code:0u a:0.0f b:0.0f];
    return NO;
}

- (void)syncDrawableMetricsAndEmitResize {
    if (metalView == nil || metalLayer == nil || window == nil) {
        return;
    }
    CGFloat s = window.backingScaleFactor;
    if (s <= 0.0) {
        s = 1.0;
    }
    NSRect bounds = metalView.bounds;
    uint32_t newW = (uint32_t)(bounds.size.width > 1.0 ? bounds.size.width : 1.0);
    uint32_t newH = (uint32_t)(bounds.size.height > 1.0 ? bounds.size.height : 1.0);
    width = newW;
    height = newH;
    scale = (float)s;
    metalLayer.contentsScale = s;
    metalLayer.drawableSize = CGSizeMake((CGFloat)newW * s, (CGFloat)newH * s);
    [self pushEventKind:FLETCH_EV_RESIZE code:0u a:(float)newW b:(float)newH];
}

- (void)windowDidResize:(NSNotification *)notification {
    (void)notification;
    [self syncDrawableMetricsAndEmitResize];
}

- (void)windowDidChangeBackingProperties:(NSNotification *)notification {
    (void)notification;
    [self syncDrawableMetricsAndEmitResize];
}

- (void)windowDidResignKey:(NSNotification *)notification {
    (void)notification;
    for (uint32_t i = 0u; i < 82u; i++) {
        if (cmdHeldKeys[i] != 0u) {
            [self pushEventKind:FLETCH_EV_KEY_UP code:i a:0.0f b:0.0f];
            cmdHeldKeys[i] = 0u;
        }
    }
    static const struct { NSEventModifierFlags mask; uint32_t key; } kModMap[8] = {
        { NX_DEVICELSHIFTKEYMASK, 46u },
        { NX_DEVICERSHIFTKEYMASK, 47u },
        { NX_DEVICELCTLKEYMASK,   48u },
        { NX_DEVICERCTLKEYMASK,   49u },
        { NX_DEVICELALTKEYMASK,   50u },
        { NX_DEVICERALTKEYMASK,   51u },
        { NX_DEVICELCMDKEYMASK,   52u },
        { NX_DEVICERCMDKEYMASK,   53u },
    };
    BOOL emittedDev = NO;
    for (int i = 0; i < 8; i++) {
        if ((prevMods & kModMap[i].mask) != 0) {
            [self pushEventKind:FLETCH_EV_KEY_UP code:kModMap[i].key a:0.0f b:0.0f];
            emittedDev = YES;
        }
    }
    if (!emittedDev) {
        if ((prevMods & NSEventModifierFlagShift) != 0) [self pushEventKind:FLETCH_EV_KEY_UP code:46u a:0.0f b:0.0f];
        if ((prevMods & NSEventModifierFlagControl) != 0) [self pushEventKind:FLETCH_EV_KEY_UP code:48u a:0.0f b:0.0f];
        if ((prevMods & NSEventModifierFlagOption) != 0) [self pushEventKind:FLETCH_EV_KEY_UP code:50u a:0.0f b:0.0f];
        if ((prevMods & NSEventModifierFlagCommand) != 0) [self pushEventKind:FLETCH_EV_KEY_UP code:52u a:0.0f b:0.0f];
    }
    prevMods = 0;
    if (metalView != nil) {
        [metalView.inputContext discardMarkedText];
        if ([metalView conformsToProtocol:@protocol(NSTextInputClient)]) {
            [(id<NSTextInputClient>)metalView unmarkText];
        }
    }
}

- (void)dealloc {
    if (texSlots != NULL) {
        for (size_t i = 0; i < texLen; i++) {
            texSlots[i].tex = nil;
        }
        free(texSlots);
        texSlots = NULL;
    }
    free(texFree);
    texFree = NULL;
    if (meshSlots != NULL) {
        for (size_t i = 0; i < meshLen; i++) {
            meshSlots[i].vbuf = nil;
            meshSlots[i].ibuf = nil;
        }
        free(meshSlots);
        meshSlots = NULL;
    }
    free(meshFree);
    meshFree = NULL;
    if (rtSlots != NULL) {
        for (size_t i = 0; i < rtLen; i++) {
            rtSlots[i].depthTex = nil;
            rtSlots[i].msaaColorTex = nil;
            rtSlots[i].msaaDepthTex = nil;
        }
        free(rtSlots);
        rtSlots = NULL;
    }
    free(rtFree);
    rtFree = NULL;
    if (shaderSlots != NULL) {
        for (size_t i = 0; i < shaderLen; i++) {
            for (int f = 0; f < 3; f++) {
                for (int b = 0; b < 4; b++) {
                    shaderSlots[i].pso[f][b] = nil;
                }
            }
            for (int b = 0; b < 4; b++) {
                shaderSlots[i].psoMsaa[b] = nil;
                shaderSlots[i].psoMsaaHdr[b] = nil;
            }
        }
        free(shaderSlots);
        shaderSlots = NULL;
    }
    free(shaderFree);
    shaderFree = NULL;
    if (shader3dSlots != NULL) {
        for (size_t i = 0; i < shader3dLen; i++) {
            for (int f = 0; f < 3; f++) {
                for (int b = 0; b < 4; b++) {
                    shader3dSlots[i].pso[f][b] = nil;
                    shader3dSlots[i].psoInst[f][b] = nil;
                }
            }
            for (int b = 0; b < 4; b++) {
                shader3dSlots[i].psoMsaa[b] = nil;
                shader3dSlots[i].psoInstMsaa[b] = nil;
                shader3dSlots[i].psoMsaaHdr[b] = nil;
                shader3dSlots[i].psoInstMsaaHdr[b] = nil;
            }
            shader3dSlots[i].psoShadow = nil;
            shader3dSlots[i].psoShadowInst = nil;
        }
        free(shader3dSlots);
        shader3dSlots = NULL;
    }
    free(shader3dFree);
    shader3dFree = NULL;
    free(stagedCmds);
    stagedCmds = NULL;
    for (int i = 0; i < FLETCH_RING_SLOTS; i++) {
        instBuf[i] = nil;
    }
}

@end

@implementation FletchMetalView

- (instancetype)initWithFrame:(NSRect)frameRect {
    self = [super initWithFrame:frameRect];
    if (self != nil) {
        markedText = [[NSMutableString alloc] init];
        markedRange = NSMakeRange(NSNotFound, 0u);
        selectedRange = NSMakeRange(0u, 0u);
    }
    return self;
}

- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if (trackingArea != nil) {
        [self removeTrackingArea:trackingArea];
        trackingArea = nil;
    }
    NSTrackingAreaOptions opts =
        NSTrackingCursorUpdate |
        NSTrackingMouseEnteredAndExited |
        NSTrackingActiveInKeyWindow |
        NSTrackingInVisibleRect;
    trackingArea = [[NSTrackingArea alloc] initWithRect:NSZeroRect options:opts owner:self userInfo:nil];
    [self addTrackingArea:trackingArea];
}

- (BOOL)wantsUpdateLayer {
    return YES;
}

- (CALayer *)makeBackingLayer {
    CAMetalLayer *layer = [CAMetalLayer layer];
    layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    layer.framebufferOnly = NO;
    return layer;
}

- (BOOL)acceptsFirstResponder {
    return YES;
}

static void fletch_mac_emit_utf16_chars(FletchMacCtx *c, NSString *chars) {
    if (c == nil || chars == nil || chars.length == 0u) return;
    for (NSUInteger i = 0u; i < chars.length; i++) {
        unichar ch = [chars characterAtIndex:i];
        if (ch >= 0xD800u && ch <= 0xDBFFu && i + 1u < chars.length) {
            unichar lo = [chars characterAtIndex:i + 1u];
            if (lo >= 0xDC00u && lo <= 0xDFFFu) {
                uint32_t cp = 0x10000u + (((uint32_t)(ch - 0xD800u) << 10) | (uint32_t)(lo - 0xDC00u));
                [c pushEventKind:FLETCH_EV_CHAR code:cp a:0.0f b:0.0f];
                i += 1u;
                continue;
            }
        }
        if (ch >= 32u && ch != 127u && (ch < 0xD800u || ch > 0xDFFFu) && (ch < 0xF700u || ch > 0xF8FFu)) {
            [c pushEventKind:FLETCH_EV_CHAR code:(uint32_t)ch a:0.0f b:0.0f];
        }
    }
}

static size_t fletch_mac_utf8_trunc_len(const char *s, size_t totalLen, size_t maxBytes) {
    size_t n = totalLen < maxBytes ? totalLen : maxBytes;
    if (n < totalLen && n > 0u) {
        size_t back = n;
        while (back > 0u && (((uint8_t)s[back]) & 0xC0u) == 0x80u) {
            back -= 1u;
        }
        if (back < n) {
            uint8_t lead = (uint8_t)s[back];
            size_t need = 1u;
            if ((lead & 0xE0u) == 0xC0u) need = 2u;
            else if ((lead & 0xF0u) == 0xE0u) need = 3u;
            else if ((lead & 0xF8u) == 0xF0u) need = 4u;
            if (back + need > n) {
                n = back;
            }
        }
    }
    return n;
}

static uint32_t fletch_mac_utf8_snap_cursor(const char *s, size_t len, size_t cur) {
    size_t c = cur < len ? cur : len;
    while (c > 0u && c < len && (((uint8_t)s[c]) & 0xC0u) == 0x80u) {
        c -= 1u;
    }
    return (uint32_t)c;
}

- (NSPoint)toTopLeft:(NSEvent *)event {
    NSPoint loc = [self convertPoint:event.locationInWindow fromView:nil];
    NSRect bounds = self.bounds;
    return NSMakePoint(loc.x, bounds.size.height - loc.y);
}

- (BOOL)performKeyEquivalent:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil || self.window == nil || self.window.firstResponder != self) {
        return NO;
    }
    if (event.type == NSEventTypeKeyDown && (event.modifierFlags & NSEventModifierFlagCommand) != 0) {
        int32_t key = map_mac_keycode(event.keyCode);
        if (key >= 0 && key < 82) {
            c->cmdHeldKeys[key] = 1u;
            [c pushEventKind:(event.isARepeat ? FLETCH_EV_KEY_REPEAT : FLETCH_EV_KEY_DOWN)
                        code:(uint32_t)key
                           a:0.0f
                           b:0.0f];
            return YES;
        }
    }
    return NO;
}

- (void)keyDown:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) {
        return;
    }
    BOOL isCmdOrCtrl = (event.modifierFlags & (NSEventModifierFlagCommand | NSEventModifierFlagControl)) != 0;
    if (!isCmdOrCtrl) {
        BOOL hadMarked = (markedText.length > 0u);
        [self interpretKeyEvents:@[event]];
        if (hadMarked || markedText.length > 0u) {
            return;
        }
    }
    int32_t key = map_mac_keycode(event.keyCode);
    if (key >= 0 && key < 82) {
        if ((event.modifierFlags & NSEventModifierFlagCommand) != 0) {
            c->cmdHeldKeys[key] = 1u;
        }
        if (event.isARepeat) {
            [c pushEventKind:FLETCH_EV_KEY_REPEAT code:(uint32_t)key a:0.0f b:0.0f];
        } else {
            [c pushEventKind:FLETCH_EV_KEY_DOWN code:(uint32_t)key a:0.0f b:0.0f];
        }
    }
}

- (void)doCommandBySelector:(SEL)selector {
    (void)selector;
}

- (void)insertText:(id)string replacementRange:(NSRange)replacementRange {
    (void)replacementRange;
    FletchMacCtx *c = ctx;
    NSString *text = [string isKindOfClass:[NSAttributedString class]]
        ? [(NSAttributedString *)string string]
        : (NSString *)string;
    [markedText setString:@""];
    markedRange = NSMakeRange(NSNotFound, 0u);
    selectedRange = NSMakeRange(0u, 0u);
    if (c != nil) {
        c->imePreedit[0] = '\0';
        c->imeCursor = 0u;
        fletch_mac_emit_utf16_chars(c, text);
    }
}

- (void)setMarkedText:(id)string selectedRange:(NSRange)selRange replacementRange:(NSRange)replacementRange {
    (void)replacementRange;
    FletchMacCtx *c = ctx;
    NSString *text = [string isKindOfClass:[NSAttributedString class]]
        ? [(NSAttributedString *)string string]
        : (NSString *)string;
    if (text == nil || text.length == 0u) {
        [self unmarkText];
        return;
    }
    [markedText setString:text];
    markedRange = NSMakeRange(0u, text.length);
    NSUInteger loc = selRange.location > text.length ? text.length : selRange.location;
    if (loc > 0u && loc < text.length) {
        unichar prev = [text characterAtIndex:(loc - 1u)];
        unichar cur = [text characterAtIndex:loc];
        if (prev >= 0xD800u && prev <= 0xDBFFu && cur >= 0xDC00u && cur <= 0xDFFFu) {
            loc -= 1u;
        }
    }
    NSUInteger len = selRange.length;
    if (len > text.length - loc) len = text.length - loc;
    selectedRange = NSMakeRange(loc, len);
    if (c != nil) {
        const char *utf8 = text.UTF8String;
        if (utf8 != NULL) {
            size_t total = strlen(utf8);
            size_t copied = fletch_mac_utf8_trunc_len(utf8, total, 511u);
            memcpy(c->imePreedit, utf8, copied);
            c->imePreedit[copied] = '\0';
            NSUInteger byteOff = [[text substringToIndex:loc] lengthOfBytesUsingEncoding:NSUTF8StringEncoding];
            c->imeCursor = fletch_mac_utf8_snap_cursor(c->imePreedit, copied, (size_t)byteOff);
        } else {
            c->imePreedit[0] = '\0';
            c->imeCursor = 0u;
        }
    }
}

- (void)unmarkText {
    [markedText setString:@""];
    markedRange = NSMakeRange(NSNotFound, 0u);
    selectedRange = NSMakeRange(0u, 0u);
    FletchMacCtx *c = ctx;
    if (c != nil) {
        c->imePreedit[0] = '\0';
        c->imeCursor = 0u;
    }
}

- (BOOL)hasMarkedText {
    return markedText.length > 0u;
}

- (NSRange)markedRange {
    return markedText.length > 0u ? markedRange : NSMakeRange(NSNotFound, 0u);
}

- (NSRange)selectedRange {
    return selectedRange;
}

- (NSArray<NSAttributedStringKey> *)validAttributesForMarkedText {
    return @[];
}

- (NSAttributedString *)attributedSubstringForProposedRange:(NSRange)range actualRange:(NSRangePointer)actualRange {
    (void)range;
    if (actualRange != NULL) *actualRange = NSMakeRange(NSNotFound, 0u);
    return nil;
}

- (NSUInteger)characterIndexForPoint:(NSPoint)point {
    (void)point;
    return 0u;
}

- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actualRange {
    (void)range;
    if (actualRange != NULL) *actualRange = NSMakeRange(0u, 0u);
    if (self.window == nil) return NSZeroRect;
    return [self.window convertRectToScreen:[self convertRect:NSMakeRect(0.0, 0.0, 0.0, 0.0) toView:nil]];
}

- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender {
    NSPasteboard *pb = [sender draggingPasteboard];
    if ([pb canReadObjectForClasses:@[[NSURL class]] options:@{NSPasteboardURLReadingFileURLsOnlyKey: @YES}]) {
        return NSDragOperationCopy;
    }
    return NSDragOperationNone;
}

- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender {
    FletchMacCtx *c = ctx;
    if (c == nil) {
        return NO;
    }
    NSPasteboard *pb = [sender draggingPasteboard];
    NSArray<NSURL *> *urls = [pb readObjectsForClasses:@[[NSURL class]] options:@{NSPasteboardURLReadingFileURLsOnlyKey: @YES}];
    if (urls == nil || urls.count == 0u) {
        return NO;
    }
    for (NSURL *u in urls) {
        const char *p = u.fileSystemRepresentation;
        if (p != NULL && p[0] != '\0') {
            [c pushDroppedFile:p];
        }
    }
    return YES;
}

- (void)keyUp:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) {
        return;
    }
    int32_t key = map_mac_keycode(event.keyCode);
    if (key >= 0) {
        if (key < 82) {
            c->cmdHeldKeys[key] = 0u;
        }
        [c pushEventKind:FLETCH_EV_KEY_UP code:(uint32_t)key a:0.0f b:0.0f];
    }
}

- (void)flagsChanged:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) {
        return;
    }
    NSEventModifierFlags prev = c->prevMods;
    NSEventModifierFlags mods = event.modifierFlags;
    NSEventModifierFlags diff = mods ^ prev;
    c->prevMods = mods;
    static const struct { NSEventModifierFlags mask; uint32_t key; } kModMap[8] = {
        { NX_DEVICELSHIFTKEYMASK, 46u },
        { NX_DEVICERSHIFTKEYMASK, 47u },
        { NX_DEVICELCTLKEYMASK,   48u },
        { NX_DEVICERCTLKEYMASK,   49u },
        { NX_DEVICELALTKEYMASK,   50u },
        { NX_DEVICERALTKEYMASK,   51u },
        { NX_DEVICELCMDKEYMASK,   52u },
        { NX_DEVICERCMDKEYMASK,   53u },
    };
    BOOL emittedDev = NO;
    for (int i = 0; i < 8; i++) {
        if ((diff & kModMap[i].mask) != 0) {
            BOOL down = (mods & kModMap[i].mask) != 0;
            [c pushEventKind:(down ? FLETCH_EV_KEY_DOWN : FLETCH_EV_KEY_UP) code:kModMap[i].key a:0.0f b:0.0f];
            emittedDev = YES;
        }
    }
    if (!emittedDev && diff != 0) {
        int32_t key = map_mac_keycode(event.keyCode);
        if (key >= 0) {
            BOOL down = NO;
            BOOL matched = YES;
            if (diff & NSEventModifierFlagShift) {
                down = (mods & NSEventModifierFlagShift) != 0;
            } else if (diff & NSEventModifierFlagControl) {
                down = (mods & NSEventModifierFlagControl) != 0;
            } else if (diff & NSEventModifierFlagOption) {
                down = (mods & NSEventModifierFlagOption) != 0;
            } else if (diff & NSEventModifierFlagCommand) {
                down = (mods & NSEventModifierFlagCommand) != 0;
            } else {
                matched = NO;
            }
            if (matched) {
                [c pushEventKind:(down ? FLETCH_EV_KEY_DOWN : FLETCH_EV_KEY_UP) code:(uint32_t)key a:0.0f b:0.0f];
            }
        }
    }
    if ((prev & NSEventModifierFlagCommand) != 0 && (mods & NSEventModifierFlagCommand) == 0) {
        for (uint32_t i = 0u; i < 82u; i++) {
            if (c->cmdHeldKeys[i] != 0u) {
                [c pushEventKind:FLETCH_EV_KEY_UP code:i a:0.0f b:0.0f];
                c->cmdHeldKeys[i] = 0u;
            }
        }
    }
}

- (void)mouseDown:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    [c pushEventKind:FLETCH_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
    [c pushEventKind:FLETCH_EV_MOUSE_DOWN code:0u a:(float)p.x b:(float)p.y];
}

- (void)mouseUp:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    [c pushEventKind:FLETCH_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
    [c pushEventKind:FLETCH_EV_MOUSE_UP code:0u a:(float)p.x b:(float)p.y];
}

- (void)rightMouseDown:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    [c pushEventKind:FLETCH_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
    [c pushEventKind:FLETCH_EV_MOUSE_DOWN code:1u a:(float)p.x b:(float)p.y];
}

- (void)rightMouseUp:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    [c pushEventKind:FLETCH_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
    [c pushEventKind:FLETCH_EV_MOUSE_UP code:1u a:(float)p.x b:(float)p.y];
}

- (void)otherMouseDown:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    uint32_t btn = (uint32_t)(event.buttonNumber < 5 ? event.buttonNumber : 4);
    [c pushEventKind:FLETCH_EV_MOUSE_DOWN code:btn a:(float)p.x b:(float)p.y];
}

- (void)otherMouseUp:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    uint32_t btn = (uint32_t)(event.buttonNumber < 5 ? event.buttonNumber : 4);
    [c pushEventKind:FLETCH_EV_MOUSE_UP code:btn a:(float)p.x b:(float)p.y];
}

- (void)mouseMoved:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint localPt = [self convertPoint:event.locationInWindow fromView:nil];
    if (!c->cursorHidden && c->currentCursor != nil && NSPointInRect(localPt, self.bounds)) {
        [c->currentCursor set];
    }
    if (c->cursorLocked) {
        [c pushEventKind:FLETCH_EV_MOUSE_MOVE code:1u a:(float)event.deltaX b:(float)event.deltaY];
    } else {
        NSPoint p = [self toTopLeft:event];
        [c pushEventKind:FLETCH_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
    }
}

- (void)cursorUpdate:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil || c->cursorHidden) return;
    NSPoint localPt = [self convertPoint:event.locationInWindow fromView:nil];
    if (!NSPointInRect(localPt, self.bounds)) return;
    if (c->currentCursor != nil) {
        [c->currentCursor set];
    } else {
        [[NSCursor arrowCursor] set];
    }
}

- (void)mouseDragged:(NSEvent *)event {
    [self mouseMoved:event];
}

- (void)rightMouseDragged:(NSEvent *)event {
    [self mouseMoved:event];
}

- (void)scrollWheel:(NSEvent *)event {
    FletchMacCtx *c = ctx;
    if (c == nil) return;
    [c pushEventKind:FLETCH_EV_MOUSE_WHEEL
                code:0u
                   a:(float)event.scrollingDeltaX
                   b:(float)event.scrollingDeltaY];
}

@end

static void configure_blend(MTLRenderPipelineColorAttachmentDescriptor *att, uint32_t blendMode) {
    att.blendingEnabled = YES;
    att.rgbBlendOperation = MTLBlendOperationAdd;
    att.alphaBlendOperation = MTLBlendOperationAdd;
    switch (blendMode) {
        case 1u: // Additive
            att.sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
            att.destinationRGBBlendFactor = MTLBlendFactorOne;
            att.sourceAlphaBlendFactor = MTLBlendFactorZero;
            att.destinationAlphaBlendFactor = MTLBlendFactorOne;
            break;
        case 2u: // Multiply
            att.sourceRGBBlendFactor = MTLBlendFactorDestinationColor;
            att.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
            att.sourceAlphaBlendFactor = MTLBlendFactorZero;
            att.destinationAlphaBlendFactor = MTLBlendFactorOne;
            break;
        case 3u: // Premultiplied
            att.sourceRGBBlendFactor = MTLBlendFactorOne;
            att.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
            att.sourceAlphaBlendFactor = MTLBlendFactorOne;
            att.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
            break;
        default: // Straight-alpha src-over matching fletch.Framebuffer.set_pixel.
            att.sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
            att.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
            att.sourceAlphaBlendFactor = MTLBlendFactorOne;
            att.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
            break;
    }
}

static BOOL init_metal_common(FletchMacCtx *ctx, MTLPixelFormat colorFormat) {
    id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
    if (dev == nil) {
        return NO;
    }
    id<MTLCommandQueue> q = [dev newCommandQueue];
    if (q == nil) {
        return NO;
    }
    NSError *err = nil;
    NSString *src = [NSString stringWithUTF8String:kFletchMetalShaderSource];
    MTLCompileOptions *opts = [[MTLCompileOptions alloc] init];
    id<MTLLibrary> lib = [dev newLibraryWithSource:src options:opts error:&err];
    if (lib == nil) {
        return NO;
    }
    id<MTLFunction> vs = [lib newFunctionWithName:@"fletch_vs"];
    id<MTLFunction> vs3d = [lib newFunctionWithName:@"fletch_vs_3d_env"];
    id<MTLFunction> vs3dInst = [lib newFunctionWithName:@"fletch_vs_3d_inst"];
    id<MTLFunction> vsShadow = [lib newFunctionWithName:@"fletch_vs_shadow"];
    id<MTLFunction> vsShadowInst = [lib newFunctionWithName:@"fletch_vs_shadow_inst"];
    id<MTLFunction> vsSky = [lib newFunctionWithName:@"fletch_vs_skybox"];
    id<MTLFunction> fs = [lib newFunctionWithName:@"fletch_fs"];
    id<MTLFunction> fs3d = [lib newFunctionWithName:@"fletch_fs_3d"];
    id<MTLFunction> fsSky = [lib newFunctionWithName:@"fletch_fs_skybox"];
    if (vs == nil || vs3d == nil || vs3dInst == nil || vsShadow == nil || vsShadowInst == nil ||
        vsSky == nil || fs == nil || fs3d == nil || fsSky == nil) {
        return NO;
    }

    MTLPixelFormat fmts[3] = { colorFormat, MTLPixelFormatRGBA8Unorm, MTLPixelFormatRGBA16Float };
    for (int f = 0; f < 3; f++) {
        for (uint32_t b = 0u; b < 4u; b++) {
            MTLRenderPipelineDescriptor *desc = [[MTLRenderPipelineDescriptor alloc] init];
            desc.vertexFunction = vs;
            desc.fragmentFunction = fs;
            desc.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
            MTLRenderPipelineColorAttachmentDescriptor *att = desc.colorAttachments[0];
            att.pixelFormat = fmts[f];
            configure_blend(att, b);
            ctx->pipeline2d[f][b] = [dev newRenderPipelineStateWithDescriptor:desc error:&err];
            if (ctx->pipeline2d[f][b] == nil) return NO;

            MTLRenderPipelineDescriptor *desc3d = [[MTLRenderPipelineDescriptor alloc] init];
            desc3d.vertexFunction = vs3d;
            desc3d.fragmentFunction = fs3d;
            desc3d.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
            MTLRenderPipelineColorAttachmentDescriptor *att3d = desc3d.colorAttachments[0];
            att3d.pixelFormat = fmts[f];
            configure_blend(att3d, b);
            ctx->pipeline3d[f][b] = [dev newRenderPipelineStateWithDescriptor:desc3d error:&err];
            if (ctx->pipeline3d[f][b] == nil) return NO;

            MTLRenderPipelineDescriptor *desc3dI = [[MTLRenderPipelineDescriptor alloc] init];
            desc3dI.vertexFunction = vs3dInst;
            desc3dI.fragmentFunction = fs3d;
            desc3dI.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
            MTLRenderPipelineColorAttachmentDescriptor *att3dI = desc3dI.colorAttachments[0];
            att3dI.pixelFormat = fmts[f];
            configure_blend(att3dI, b);
            ctx->pipeline3dInst[f][b] = [dev newRenderPipelineStateWithDescriptor:desc3dI error:&err];
            if (ctx->pipeline3dInst[f][b] == nil) return NO;
        }
        MTLRenderPipelineDescriptor *skyDesc = [[MTLRenderPipelineDescriptor alloc] init];
        skyDesc.vertexFunction = vsSky;
        skyDesc.fragmentFunction = fsSky;
        skyDesc.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
        skyDesc.colorAttachments[0].pixelFormat = fmts[f];
        ctx->pipelineSkybox[f] = [dev newRenderPipelineStateWithDescriptor:skyDesc error:&err];
        if (ctx->pipelineSkybox[f] == nil) return NO;
    }

    if ([dev supportsTextureSampleCount:4]) {
        for (uint32_t b = 0u; b < 4u; b++) {
            MTLRenderPipelineDescriptor *d2 = [[MTLRenderPipelineDescriptor alloc] init];
            d2.rasterSampleCount = 4;
            d2.vertexFunction = vs;
            d2.fragmentFunction = fs;
            d2.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
            d2.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
            configure_blend(d2.colorAttachments[0], b);
            ctx->pipeline2dMsaa[b] = [dev newRenderPipelineStateWithDescriptor:d2 error:&err];
            d2.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA16Float;
            ctx->pipeline2dMsaaHdr[b] = [dev newRenderPipelineStateWithDescriptor:d2 error:&err];

            MTLRenderPipelineDescriptor *d3 = [[MTLRenderPipelineDescriptor alloc] init];
            d3.rasterSampleCount = 4;
            d3.vertexFunction = vs3d;
            d3.fragmentFunction = fs3d;
            d3.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
            d3.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
            configure_blend(d3.colorAttachments[0], b);
            ctx->pipeline3dMsaa[b] = [dev newRenderPipelineStateWithDescriptor:d3 error:&err];
            d3.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA16Float;
            ctx->pipeline3dMsaaHdr[b] = [dev newRenderPipelineStateWithDescriptor:d3 error:&err];

            MTLRenderPipelineDescriptor *d3i = [[MTLRenderPipelineDescriptor alloc] init];
            d3i.rasterSampleCount = 4;
            d3i.vertexFunction = vs3dInst;
            d3i.fragmentFunction = fs3d;
            d3i.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
            d3i.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
            configure_blend(d3i.colorAttachments[0], b);
            ctx->pipeline3dInstMsaa[b] = [dev newRenderPipelineStateWithDescriptor:d3i error:&err];
            d3i.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA16Float;
            ctx->pipeline3dInstMsaaHdr[b] = [dev newRenderPipelineStateWithDescriptor:d3i error:&err];
        }
        MTLRenderPipelineDescriptor *ds = [[MTLRenderPipelineDescriptor alloc] init];
        ds.rasterSampleCount = 4;
        ds.vertexFunction = vsSky;
        ds.fragmentFunction = fsSky;
        ds.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
        ds.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
        ctx->pipelineSkyboxMsaa = [dev newRenderPipelineStateWithDescriptor:ds error:&err];
        ds.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA16Float;
        ctx->pipelineSkyboxMsaaHdr = [dev newRenderPipelineStateWithDescriptor:ds error:&err];
    }

    MTLRenderPipelineDescriptor *shd = [[MTLRenderPipelineDescriptor alloc] init];
    shd.vertexFunction = vsShadow;
    shd.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
    ctx->pipelineShadow = [dev newRenderPipelineStateWithDescriptor:shd error:&err];
    if (ctx->pipelineShadow == nil) return NO;

    MTLRenderPipelineDescriptor *shdi = [[MTLRenderPipelineDescriptor alloc] init];
    shdi.vertexFunction = vsShadowInst;
    shdi.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
    ctx->pipelineShadowInst = [dev newRenderPipelineStateWithDescriptor:shdi error:&err];
    if (ctx->pipelineShadowInst == nil) return NO;

    const NSUInteger anisoVals[5] = { 1u, 2u, 4u, 8u, 16u };
    for (uint32_t fi = 0u; fi < 3u; fi++) {
        for (uint32_t wi = 0u; wi < 2u; wi++) {
            for (uint32_t ai = 0u; ai < 5u; ai++) {
                MTLSamplerDescriptor *sd = [[MTLSamplerDescriptor alloc] init];
                sd.minFilter = (fi >= 1u) ? MTLSamplerMinMagFilterLinear : MTLSamplerMinMagFilterNearest;
                sd.magFilter = (fi >= 1u) ? MTLSamplerMinMagFilterLinear : MTLSamplerMinMagFilterNearest;
                sd.mipFilter = (fi == 2u || (fi > 0u && ai > 0u)) ? MTLSamplerMipFilterLinear : MTLSamplerMipFilterNotMipmapped;
                sd.sAddressMode = (wi == 1u) ? MTLSamplerAddressModeRepeat : MTLSamplerAddressModeClampToEdge;
                sd.tAddressMode = (wi == 1u) ? MTLSamplerAddressModeRepeat : MTLSamplerAddressModeClampToEdge;
                sd.maxAnisotropy = (fi > 0u) ? anisoVals[ai] : 1u;
                sd.normalizedCoordinates = YES;
                uint32_t si = fi * 10u + wi * 5u + ai;
                ctx->samplers[si] = [dev newSamplerStateWithDescriptor:sd];
                if (ctx->samplers[si] == nil) {
                    return NO;
                }
            }
        }
    }

    MTLDepthStencilDescriptor *ds2 = [[MTLDepthStencilDescriptor alloc] init];
    ds2.depthCompareFunction = MTLCompareFunctionAlways;
    ds2.depthWriteEnabled = NO;
    id<MTLDepthStencilState> dss2 = [dev newDepthStencilStateWithDescriptor:ds2];

    const MTLCompareFunction cmpFns[3] = {
        MTLCompareFunctionLess,
        MTLCompareFunctionLessEqual,
        MTLCompareFunctionAlways,
    };
    for (uint32_t dt = 0u; dt < 3u; dt++) {
        for (uint32_t dw = 0u; dw < 2u; dw++) {
            MTLDepthStencilDescriptor *ds = [[MTLDepthStencilDescriptor alloc] init];
            ds.depthCompareFunction = cmpFns[dt];
            ds.depthWriteEnabled = (dw != 0u) ? YES : NO;
            ctx->depthStates3d[dt][dw] = [dev newDepthStencilStateWithDescriptor:ds];
            if (ctx->depthStates3d[dt][dw] == nil) return NO;
        }
    }
    id<MTLDepthStencilState> dss3 = ctx->depthStates3d[0][1];

    MTLDepthStencilDescriptor *dsskyd = [[MTLDepthStencilDescriptor alloc] init];
    dsskyd.depthCompareFunction = MTLCompareFunctionLessEqual;
    dsskyd.depthWriteEnabled = NO;
    id<MTLDepthStencilState> dssSky = [dev newDepthStencilStateWithDescriptor:dsskyd];
    if (dss2 == nil || dss3 == nil || dssSky == nil) {
        return NO;
    }

    MTLTextureDescriptor *dsh =
        [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
                                                         width:1
                                                        height:1
                                                     mipmapped:NO];
    dsh.storageMode = MTLStorageModePrivate;
    dsh.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
    id<MTLTexture> dst = [dev newTextureWithDescriptor:dsh];
    if (dst == nil) return NO;
    id<MTLCommandBuffer> initCb = [q commandBuffer];
    MTLRenderPassDescriptor *initRp = [MTLRenderPassDescriptor renderPassDescriptor];
    initRp.depthAttachment.texture = dst;
    initRp.depthAttachment.loadAction = MTLLoadActionClear;
    initRp.depthAttachment.storeAction = MTLStoreActionStore;
    initRp.depthAttachment.clearDepth = 1.0;
    id<MTLRenderCommandEncoder> initEnc = [initCb renderCommandEncoderWithDescriptor:initRp];
    [initEnc endEncoding];
    [initCb commit];
    [initCb waitUntilCompleted];

    MTLTextureDescriptor *wdesc =
        [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                         width:1
                                                        height:1
                                                     mipmapped:NO];
    wdesc.usage = MTLTextureUsageShaderRead;
    id<MTLTexture> wt = [dev newTextureWithDescriptor:wdesc];
    if (wt == nil) {
        return NO;
    }
    uint8_t whitePx[4] = {255u, 255u, 255u, 255u};
    [wt replaceRegion:MTLRegionMake2D(0, 0, 1, 1) mipmapLevel:0 withBytes:whitePx bytesPerRow:4];

    ctx->device = dev;
    ctx->queue = q;
    ctx->depthState2d = dss2;
    ctx->depthState3d = dss3;
    ctx->depthStateSkybox = dssSky;
    ctx->whiteTex = wt;
    ctx->dummyShadowTex = dst;
    memset(&ctx->env3d, 0, sizeof(ctx->env3d));
    ctx->frameSem = dispatch_semaphore_create(FLETCH_RING_SLOTS);
    ctx->ringIndex = 0u;
    ctx->clearColor = MTLClearColorMake(0.0, 0.0, 0.0, 1.0);
    ctx->blendMode = 0u;
    ctx->depthTest3d = 0u;
    ctx->depthWrite3d = 1u;
    ctx->cullMode3d = 0u;
    ctx->scissorEnabled = NO;
    ctx->rtDepth = 0;
    ctx->texCap = FLETCH_TEX_INIT_CAP;
    ctx->texSlots = calloc(ctx->texCap, sizeof(FletchTexSlot));
    ctx->texFreeCap = FLETCH_TEX_INIT_CAP;
    ctx->texFree = calloc(ctx->texFreeCap, sizeof(uint32_t));
    ctx->rtCap = 16u;
    ctx->rtSlots = calloc(ctx->rtCap, sizeof(FletchRtSlot));
    ctx->rtFreeCap = 16u;
    ctx->rtFree = calloc(ctx->rtFreeCap, sizeof(uint32_t));
    ctx->shaderCap = 16u;
    ctx->shaderSlots = calloc(ctx->shaderCap, sizeof(FletchShaderSlot));
    ctx->shaderFreeCap = 16u;
    ctx->shaderFree = calloc(ctx->shaderFreeCap, sizeof(uint32_t));
    ctx->shader3dCap = 16u;
    ctx->shader3dSlots = calloc(ctx->shader3dCap, sizeof(FletchShader3DSlot));
    ctx->shader3dFreeCap = 16u;
    ctx->shader3dFree = calloc(ctx->shader3dFreeCap, sizeof(uint32_t));
    ctx->ext3d.pbr_ext[2] = 0.2f;
    ctx->ext3d.extra_meta[1] = 1.0f;
    ctx->ext3d.fog_height[2] = 1.0f;
    ctx->stagedCmdCap = 256u;
    ctx->stagedCmds = calloc(ctx->stagedCmdCap, sizeof(FletchDrawCmd));
    if (ctx->texSlots == NULL || ctx->texFree == NULL ||
        ctx->rtSlots == NULL || ctx->rtFree == NULL ||
        ctx->shaderSlots == NULL || ctx->shaderFree == NULL ||
        ctx->shader3dSlots == NULL || ctx->shader3dFree == NULL ||
        ctx->stagedCmds == NULL) {
        return NO;
    }
    return YES;
}

static id<MTLTexture> lookup_texture_and_sampler(
    FletchMacCtx *ctx,
    uint32_t slot,
    uint32_t gen,
    id<MTLSamplerState> __autoreleasing *outSampler
) {
    if (gen == 0u || (size_t)slot >= ctx->texLen) {
        if (outSampler != NULL) *outSampler = ctx->samplers[0];
        return ctx->whiteTex;
    }
    FletchTexSlot *s = &ctx->texSlots[slot];
    if (!s->alive || s->gen != gen || s->tex == nil) {
        if (outSampler != NULL) *outSampler = ctx->samplers[0];
        return ctx->whiteTex;
    }
    if (outSampler != NULL) {
        uint32_t fi = (s->filter <= 2u) ? (uint32_t)s->filter : 1u;
        uint32_t ai = (s->aniso <= 4u) ? (uint32_t)s->aniso : 0u;
        uint32_t si = fi * 10u + (uint32_t)(s->wrap & 1u) * 5u + ai;
        *outSampler = ctx->samplers[si];
    }
    return s->tex;
}

static uint32_t active_msaa_samples(FletchMacCtx *ctx) {
    if (ctx->rtDepth > 0) {
        int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
        if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
            return ctx->rtSlots[rti].msaaSamples > 1u ? ctx->rtSlots[rti].msaaSamples : 1u;
        }
    }
    return 1u;
}

static id<MTLTexture> active_target_texture(FletchMacCtx *ctx) {
    if (ctx->rtDepth > 0) {
        int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
        if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
            FletchRtSlot *rt = &ctx->rtSlots[rti];
            if (rt->msaaSamples > 1u && rt->msaaColorTex != nil) {
                return rt->msaaColorTex;
            }
            if ((size_t)rt->tex_slot < ctx->texLen && ctx->texSlots[rt->tex_slot].alive) {
                return ctx->texSlots[rt->tex_slot].tex;
            }
        }
        return nil;
    }
    if (ctx->offscreen) {
        return ctx->offscreenTex;
    }
    if (ctx->currentDrawable == nil && ctx->metalLayer != nil) {
        ctx->currentDrawable = [ctx->metalLayer nextDrawable];
    }
    return ctx->currentDrawable != nil ? ctx->currentDrawable.texture : nil;
}

static id<MTLTexture> ensure_depth_texture(FletchMacCtx *ctx, id<MTLTexture> target) {
    if (target == nil) {
        return nil;
    }
    if (ctx->rtDepth > 0) {
        int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
        if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
            FletchRtSlot *rt = &ctx->rtSlots[rti];
            return (rt->msaaSamples > 1u && rt->msaaDepthTex != nil) ? rt->msaaDepthTex : rt->depthTex;
        }
        return nil;
    }
    if (ctx->depthTex != nil &&
        ctx->depthTex.width == target.width &&
        ctx->depthTex.height == target.height) {
        return ctx->depthTex;
    }
    MTLTextureDescriptor *dd =
        [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
                                                         width:target.width
                                                        height:target.height
                                                     mipmapped:NO];
    dd.storageMode = MTLStorageModePrivate;
    dd.usage = MTLTextureUsageRenderTarget;
    ctx->depthTex = [ctx->device newTextureWithDescriptor:dd];
    ctx->pendingDepthClear = YES;
    return ctx->depthTex;
}

static BOOL active_is_hdr(FletchMacCtx *ctx) {
    if (ctx->rtDepth > 0) {
        int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
        if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
            return ctx->rtSlots[rti].hdr != 0u;
        }
    }
    return NO;
}

static uint32_t active_format_index(FletchMacCtx *ctx) {
    if (active_is_hdr(ctx)) {
        return 2u;
    }
    if (ctx->rtDepth > 0 || ctx->offscreen) {
        return 1u;
    }
    return 0u;
}

static float active_viewport_w(FletchMacCtx *ctx) {
    if (ctx->rtDepth > 0) {
        int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
        if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
            return (float)(ctx->rtSlots[rti].width > 0u ? ctx->rtSlots[rti].width : 1u);
        }
    }
    return (float)(ctx->width > 0u ? ctx->width : 1u);
}

static float active_viewport_h(FletchMacCtx *ctx) {
    if (ctx->rtDepth > 0) {
        int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
        if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
            return (float)(ctx->rtSlots[rti].height > 0u ? ctx->rtSlots[rti].height : 1u);
        }
    }
    return (float)(ctx->height > 0u ? ctx->height : 1u);
}

static float active_backing_scale(FletchMacCtx *ctx) {
    if (ctx->rtDepth > 0 || ctx->offscreen) {
        return 1.0f;
    }
    return ctx->scale > 0.0f ? ctx->scale : 1.0f;
}

static BOOL active_pending_clear(FletchMacCtx *ctx) {
    if (ctx->rtDepth > 0) {
        return ctx->rtSlots[ctx->rtStack[ctx->rtDepth - 1]].pendingClear;
    }
    return ctx->pendingClear;
}

static BOOL active_pending_depth_clear(FletchMacCtx *ctx) {
    if (ctx->rtDepth > 0) {
        return ctx->rtSlots[ctx->rtStack[ctx->rtDepth - 1]].pendingDepthClear;
    }
    return ctx->pendingDepthClear;
}

static MTLClearColor active_clear_color(FletchMacCtx *ctx) {
    if (ctx->rtDepth > 0) {
        return ctx->rtSlots[ctx->rtStack[ctx->rtDepth - 1]].clearColor;
    }
    return ctx->clearColor;
}

static void mark_active_cleared(FletchMacCtx *ctx) {
    if (ctx->rtDepth > 0) {
        FletchRtSlot *rt = &ctx->rtSlots[ctx->rtStack[ctx->rtDepth - 1]];
        rt->pendingClear = NO;
        rt->pendingDepthClear = NO;
    } else {
        ctx->pendingClear = NO;
        ctx->pendingDepthClear = NO;
    }
    ctx->hasSubmitted = YES;
}

static BOOL is_active_rt_tex_slot(FletchMacCtx *ctx, uint32_t slot, uint32_t gen) {
    if (gen == 0u || ctx->rtDepth <= 0) return NO;
    int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
    if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
        FletchRtSlot *rt = &ctx->rtSlots[rti];
        if (rt->tex_slot == slot && rt->tex_gen == gen) return YES;
        if (rt->depth_tex_slot == slot && rt->depth_tex_gen == gen) return YES;
    }
    return NO;
}

static BOOL apply_scissor_rect(
    FletchMacCtx *ctx,
    id<MTLRenderCommandEncoder> enc,
    id<MTLTexture> target,
    BOOL hasExtra,
    int32_t ex,
    int32_t ey,
    int32_t ew,
    int32_t eh
) {
    int64_t tw = (int64_t)target.width;
    int64_t th = (int64_t)target.height;
    int64_t x0 = 0;
    int64_t y0 = 0;
    int64_t x1 = tw;
    int64_t y1 = th;
    float s = active_backing_scale(ctx);
    if (ctx->scissorEnabled) {
        int64_t sx0 = (int64_t)((double)ctx->scissorX * (double)s);
        int64_t sy0 = (int64_t)((double)ctx->scissorY * (double)s);
        int64_t sx1 = (int64_t)(((double)ctx->scissorX + (double)ctx->scissorW) * (double)s);
        int64_t sy1 = (int64_t)(((double)ctx->scissorY + (double)ctx->scissorH) * (double)s);
        if (sx0 > x0) x0 = sx0;
        if (sy0 > y0) y0 = sy0;
        if (sx1 < x1) x1 = sx1;
        if (sy1 < y1) y1 = sy1;
    }
    if (hasExtra) {
        int64_t dx0 = (int64_t)((double)ex * (double)s);
        int64_t dy0 = (int64_t)((double)ey * (double)s);
        int64_t dx1 = (int64_t)(((double)ex + (double)ew) * (double)s);
        int64_t dy1 = (int64_t)(((double)ey + (double)eh) * (double)s);
        if (dx0 > x0) x0 = dx0;
        if (dy0 > y0) y0 = dy0;
        if (dx1 < x1) x1 = dx1;
        if (dy1 < y1) y1 = dy1;
    }
    if (x0 >= x1 || y0 >= y1) {
        return NO;
    }
    if (ctx->scissorEnabled || hasExtra) {
        MTLScissorRect sr = {
            .x = (NSUInteger)x0,
            .y = (NSUInteger)y0,
            .width = (NSUInteger)(x1 - x0),
            .height = (NSUInteger)(y1 - y0),
        };
        [enc setScissorRect:sr];
    }
    return YES;
}

static BOOL encode_empty_clear(FletchMacCtx *ctx) {
    id<MTLTexture> target = active_target_texture(ctx);
    id<MTLTexture> depth = ensure_depth_texture(ctx, target);
    if (target == nil || depth == nil) {
        return NO;
    }
    BOOL createdBuf = NO;
    if (ctx->currentCmdBuf == nil) {
        ctx->currentCmdBuf = [ctx->queue commandBuffer];
        createdBuf = (ctx->currentCmdBuf != nil);
    }
    if (ctx->currentCmdBuf == nil) {
        return NO;
    }
    MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
    rp.colorAttachments[0].texture = target;
    rp.colorAttachments[0].loadAction = MTLLoadActionClear;
    rp.colorAttachments[0].storeAction = MTLStoreActionStore;
    rp.colorAttachments[0].clearColor = active_clear_color(ctx);
    rp.depthAttachment.texture = depth;
    rp.depthAttachment.loadAction = MTLLoadActionClear;
    rp.depthAttachment.storeAction = MTLStoreActionStore;
    rp.depthAttachment.clearDepth = 1.0;
    id<MTLRenderCommandEncoder> enc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:rp];
    if (enc == nil) {
        if (createdBuf) {
            ctx->currentCmdBuf = nil;
        }
        return NO;
    }
    [enc endEncoding];
    mark_active_cleared(ctx);
    return YES;
}

uint64_t fletch_mac_offscreen_create(uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u) {
        return 0u;
    }
    @autoreleasepool {
        FletchMacCtx *ctx = [[FletchMacCtx alloc] init];
        if (!init_metal_common(ctx, MTLPixelFormatRGBA8Unorm)) {
            return 0u;
        }
        MTLTextureDescriptor *td =
            [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                             width:w
                                                            height:h
                                                         mipmapped:NO];
        td.storageMode = MTLStorageModeShared;
        td.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
        id<MTLTexture> target = [ctx->device newTextureWithDescriptor:td];
        if (target == nil) {
            return 0u;
        }
        ctx->offscreen = YES;
        ctx->offscreenTex = target;
        ctx->width = w;
        ctx->height = h;
        ctx->scale = 1.0f;
        return (uint64_t)(uintptr_t)CFBridgingRetain(ctx);
    }
}

uint64_t fletch_mac_window_create(const char *title, uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u) {
        return 0u;
    }
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        static BOOL s_app_launched = NO;
        if (!s_app_launched) {
            [NSApp finishLaunching];
            s_app_launched = YES;
        }

        FletchMacCtx *ctx = [[FletchMacCtx alloc] init];
        if (!init_metal_common(ctx, MTLPixelFormatBGRA8Unorm)) {
            return 0u;
        }

        NSRect rect = NSMakeRect(0, 0, (CGFloat)w, (CGFloat)h);
        NSWindowStyleMask style =
            NSWindowStyleMaskTitled |
            NSWindowStyleMaskClosable |
            NSWindowStyleMaskMiniaturizable |
            NSWindowStyleMaskResizable;
        NSWindow *win = [[NSWindow alloc] initWithContentRect:rect
                                                    styleMask:style
                                                      backing:NSBackingStoreBuffered
                                                        defer:NO];
        win.releasedWhenClosed = NO;
        NSString *nsTitle = (title != NULL) ? [NSString stringWithUTF8String:title] : @"fletch";
        win.title = nsTitle != nil ? nsTitle : @"fletch";
        win.acceptsMouseMovedEvents = YES;
        win.delegate = ctx;

        FletchMetalView *view = [[FletchMetalView alloc] initWithFrame:rect];
        view.wantsLayer = YES;
        view->ctx = ctx;
        [view registerForDraggedTypes:@[NSPasteboardTypeFileURL]];
        CAMetalLayer *layer = (CAMetalLayer *)view.layer;
        layer.device = ctx->device;
        layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
        layer.displaySyncEnabled = YES;
        CGFloat s = win.backingScaleFactor;
        if (s <= 0.0) {
            s = 1.0;
        }
        layer.contentsScale = s;
        layer.drawableSize = CGSizeMake((CGFloat)w * s, (CGFloat)h * s);
        win.contentView = view;
        [win center];
        [win makeKeyAndOrderFront:nil];
        [win makeFirstResponder:view];
        [NSApp activateIgnoringOtherApps:YES];

        ctx->offscreen = NO;
        ctx->window = win;
        ctx->metalView = view;
        ctx->metalLayer = layer;
        ctx->width = w;
        ctx->height = h;
        ctx->scale = (float)s;
        return (uint64_t)(uintptr_t)CFBridgingRetain(ctx);
    }
}

void fletch_mac_destroy(uint64_t handle) {
    if (handle == 0u) {
        return;
    }
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge_transfer FletchMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->currentCmdBuf == nil && !ctx->offscreen && ctx->currentDrawable != nil) {
            ctx->currentCmdBuf = [ctx->queue commandBuffer];
        }
        if (ctx->currentCmdBuf != nil) {
            [ctx->currentCmdBuf commit];
            [ctx->currentCmdBuf waitUntilCompleted];
            ctx->currentCmdBuf = nil;
        }
        if (ctx->lastSubmittedCmdBuf != nil) {
            [ctx->lastSubmittedCmdBuf waitUntilCompleted];
            ctx->lastSubmittedCmdBuf = nil;
        }
        if (ctx->semAcquired && ctx->frameSem != nil) {
            dispatch_semaphore_signal(ctx->frameSem);
            ctx->semAcquired = NO;
        }
        ctx->currentDrawable = nil;
        if (ctx->window != nil) {
            ctx->window.delegate = nil;
            [ctx->window close];
            ctx->window = nil;
        }
        if (ctx->metalView != nil) {
            ((FletchMetalView *)ctx->metalView)->ctx = nil;
            ctx->metalView = nil;
        }
        ctx->metalLayer = nil;
        ctx->offscreenTex = nil;
        ctx->depthTex = nil;
        ctx->whiteTex = nil;
        if (@available(macOS 11.0, *)) {
            for (int hi = 0; hi < 4; hi++) {
                id<CHHapticPatternPlayer> pl = (id<CHHapticPatternPlayer>)ctx->hapticPlayersL[hi];
                id<CHHapticPatternPlayer> pr = (id<CHHapticPatternPlayer>)ctx->hapticPlayersR[hi];
                if (pl != nil) {
                    NSError *stopErr = nil;
                    @try { [pl stopAtTime:CHHapticTimeImmediate error:&stopErr]; } @catch (NSException *ignored) { (void)ignored; }
                    (void)stopErr;
                    ctx->hapticPlayersL[hi] = nil;
                }
                if (pr != nil) {
                    NSError *stopErr = nil;
                    @try { [pr stopAtTime:CHHapticTimeImmediate error:&stopErr]; } @catch (NSException *ignored) { (void)ignored; }
                    (void)stopErr;
                    ctx->hapticPlayersR[hi] = nil;
                }
                CHHapticEngine *el = (CHHapticEngine *)ctx->hapticEnginesL[hi];
                CHHapticEngine *er = (CHHapticEngine *)ctx->hapticEnginesR[hi];
                if (el != nil) {
                    @try { [el stopWithCompletionHandler:nil]; } @catch (NSException *ignored) { (void)ignored; }
                    ctx->hapticEnginesL[hi] = nil;
                }
                if (er != nil) {
                    @try { [er stopWithCompletionHandler:nil]; } @catch (NSException *ignored) { (void)ignored; }
                    ctx->hapticEnginesR[hi] = nil;
                }
                ctx->hapticControllers[hi] = nil;
                ctx->hapticUsingDefault[hi] = NO;
            }
        }
        for (int i = 0; i < FLETCH_RING_SLOTS; i++) {
            ctx->vbuf[i] = nil;
            ctx->vbufPtr[i] = NULL;
            ctx->ibuf[i] = nil;
            ctx->ibufPtr[i] = NULL;
            ctx->vbuf3d[i] = nil;
            ctx->ibuf3d[i] = nil;
        }
        ctx->depthState2d = nil;
        ctx->depthState3d = nil;
        for (int dt = 0; dt < 3; dt++) {
            for (int dw = 0; dw < 2; dw++) {
                ctx->depthStates3d[dt][dw] = nil;
            }
        }
        ctx->depthStateSkybox = nil;
        for (int f = 0; f < 3; f++) {
            for (int b = 0; b < 4; b++) {
                ctx->pipeline2d[f][b] = nil;
                ctx->pipeline3d[f][b] = nil;
                ctx->pipeline3dInst[f][b] = nil;
            }
            ctx->pipelineSkybox[f] = nil;
        }
        for (int b = 0; b < 4; b++) {
            ctx->pipeline2dMsaa[b] = nil;
            ctx->pipeline3dMsaa[b] = nil;
            ctx->pipeline3dInstMsaa[b] = nil;
            ctx->pipeline2dMsaaHdr[b] = nil;
            ctx->pipeline3dMsaaHdr[b] = nil;
            ctx->pipeline3dInstMsaaHdr[b] = nil;
        }
        ctx->pipelineSkyboxMsaa = nil;
        ctx->pipelineSkyboxMsaaHdr = nil;
        for (int i = 0; i < 30; i++) {
            ctx->samplers[i] = nil;
        }
        if (ctx->cursorLocked) {
            CGAssociateMouseAndMouseCursorPosition(true);
            ctx->cursorLocked = NO;
        }
        if (ctx->cursorHidden) {
            [NSCursor unhide];
            ctx->cursorHidden = NO;
        }
        ctx->queue = nil;
        ctx->device = nil;
    }
}

uint32_t fletch_mac_width(uint64_t handle) {
    if (handle == 0u) return 0u;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    return (uint32_t)active_viewport_w(ctx);
}

uint32_t fletch_mac_height(uint64_t handle) {
    if (handle == 0u) return 0u;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    return (uint32_t)active_viewport_h(ctx);
}

float fletch_mac_scale(uint64_t handle) {
    if (handle == 0u) return 1.0f;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    return ctx->scale;
}

void fletch_mac_set_cursor_hidden(uint64_t handle, int32_t hidden) {
    if (handle == 0u) return;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->offscreen) return;
        BOOL want = hidden != 0;
        if (want && !ctx->cursorHidden) {
            [NSCursor hide];
            ctx->cursorHidden = YES;
        } else if (!want && ctx->cursorHidden) {
            [NSCursor unhide];
            ctx->cursorHidden = NO;
        }
    }
}

void fletch_mac_set_cursor_locked(uint64_t handle, int32_t locked) {
    if (handle == 0u) return;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->offscreen) return;
        BOOL want = locked != 0;
        if (want != ctx->cursorLocked) {
            ctx->cursorLocked = want;
            CGAssociateMouseAndMouseCursorPosition(!want);
            if (want) {
                fletch_mac_set_cursor_hidden(handle, 1);
            } else {
                fletch_mac_set_cursor_hidden(handle, 0);
            }
        }
    }
}

static NSCursor *fletch_mac_resolve_cursor(uint32_t cursor_id) {
    switch (cursor_id) {
        case 1u: return [NSCursor pointingHandCursor];
        case 2u: return [NSCursor IBeamCursor];
        case 3u: return [NSCursor crosshairCursor];
        case 4u: return [NSCursor resizeLeftRightCursor];
        case 5u: return [NSCursor resizeUpDownCursor];
        case 6u:
        case 7u: {
#if defined(__MAC_15_0) && __MAC_OS_X_VERSION_MAX_ALLOWED >= __MAC_15_0
            if (@available(macOS 15.0, *)) {
                NSCursorFrameResizePosition pos = (cursor_id == 6u)
                    ? NSCursorFrameResizePositionTopRight
                    : NSCursorFrameResizePositionTopLeft;
                return [NSCursor frameResizeCursorFromPosition:pos inDirections:NSCursorFrameResizeDirectionsAll];
            }
#endif
            return [NSCursor crosshairCursor];
        }
        case 8u: return [NSCursor openHandCursor];
        case 9u: return [NSCursor closedHandCursor];
        case 10u: return [NSCursor operationNotAllowedCursor];
        default: return [NSCursor arrowCursor];
    }
}

void fletch_mac_set_mouse_cursor(uint64_t handle, uint32_t cursor_id) {
    if (handle == 0u) return;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        NSCursor *cur = fletch_mac_resolve_cursor(cursor_id);
        ctx->cursorId = cursor_id;
        ctx->currentCursor = cur;
        if (!ctx->offscreen && !ctx->cursorHidden && cur != nil && ctx->window != nil && ctx->metalView != nil && [ctx->window isKeyWindow]) {
            NSPoint localPt = [ctx->metalView convertPoint:[ctx->window mouseLocationOutsideOfEventStream] fromView:nil];
            if (NSPointInRect(localPt, ctx->metalView.bounds)) {
                [cur set];
            }
        }
    }
}

void fletch_mac_toggle_fullscreen(uint64_t handle) {
    if (handle == 0u) return;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->window != nil) {
            [ctx->window toggleFullScreen:nil];
        }
    }
}

void fletch_mac_set_title(uint64_t handle, const char *title) {
    if (handle == 0u || title == NULL) return;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->window != nil) {
            NSString *ns = [NSString stringWithUTF8String:title];
            if (ns != nil) {
                ctx->window.title = ns;
            }
        }
    }
}

void fletch_mac_set_size(uint64_t handle, uint32_t w, uint32_t h) {
    if (handle == 0u || w == 0u || h == 0u) return;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->window != nil) {
            [ctx->window setContentSize:NSMakeSize((CGFloat)w, (CGFloat)h)];
            ctx->width = w;
            ctx->height = h;
            if (ctx->metalLayer != nil) {
                CGFloat s = ctx->window.backingScaleFactor;
                if (s <= 0.0) s = 1.0;
                ctx->scale = (float)s;
                ctx->metalLayer.contentsScale = s;
                ctx->metalLayer.drawableSize = CGSizeMake((CGFloat)w * s, (CGFloat)h * s);
            }
        }
    }
}

uint64_t fletch_mac_now_ns(void) {
    static mach_timebase_info_data_t info = {0, 0};
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        mach_timebase_info(&info);
    });
    if (info.denom == 0u) return 0u;
    uint64_t ticks = mach_absolute_time();
    return (uint64_t)(((__uint128_t)ticks * info.numer) / info.denom);
}

uint32_t fletch_mac_poll_events(uint64_t handle, FletchMacEvent *out_events, size_t cap) {
    if (handle == 0u) {
        return 0u;
    }
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (!ctx->offscreen) {
            NSEvent *ev = nil;
            while ((ev = [NSApp nextEventMatchingMask:NSEventMaskAny
                                            untilDate:[NSDate distantPast]
                                               inMode:NSDefaultRunLoopMode
                                              dequeue:YES]) != nil) {
                [NSApp sendEvent:ev];
            }
            [NSApp updateWindows];
        }
        if (out_events == NULL || cap == 0u) {
            return 0u;
        }
        uint32_t n = 0u;
        while (ctx->evCount > 0u && (size_t)n < cap) {
            out_events[n] = ctx->events[ctx->evHead];
            ctx->evHead = (ctx->evHead + 1u) % FLETCH_EV_CAP;
            ctx->evCount -= 1u;
            n += 1u;
        }
        return n;
    }
}

static uint64_t alloc_tex_slot(FletchMacCtx *ctx, id<MTLTexture> tex, uint32_t w, uint32_t h) {
    uint32_t slot = 0u;
    uint32_t gen = 1u;
    if (ctx->texFreeLen > 0u) {
        ctx->texFreeLen -= 1u;
        slot = ctx->texFree[ctx->texFreeLen];
        gen = ctx->texSlots[slot].gen;
        ctx->texSlots[slot].tex = tex;
        ctx->texSlots[slot].alive = 1u;
        ctx->texSlots[slot].width = w;
        ctx->texSlots[slot].height = h;
        ctx->texSlots[slot].filter = 0u;
        ctx->texSlots[slot].wrap = 0u;
        ctx->texSlots[slot].aniso = 0u;
        ctx->texSlots[slot].rt_owned = 0u;
        ctx->texSlots[slot].is_depth = 0u;
        ctx->texSlots[slot].is_compressed = 0u;
    } else {
        if (ctx->texLen >= ctx->texCap) {
            size_t newCap = ctx->texCap * 2u;
            FletchTexSlot *next = calloc(newCap, sizeof(FletchTexSlot));
            if (next == NULL) {
                return 0u;
            }
            for (size_t i = 0; i < ctx->texCap; i++) {
                next[i].tex = ctx->texSlots[i].tex;
                next[i].gen = ctx->texSlots[i].gen;
                next[i].alive = ctx->texSlots[i].alive;
                next[i].width = ctx->texSlots[i].width;
                next[i].height = ctx->texSlots[i].height;
                next[i].filter = ctx->texSlots[i].filter;
                next[i].wrap = ctx->texSlots[i].wrap;
                next[i].aniso = ctx->texSlots[i].aniso;
                next[i].rt_owned = ctx->texSlots[i].rt_owned;
                next[i].is_depth = ctx->texSlots[i].is_depth;
                next[i].is_compressed = ctx->texSlots[i].is_compressed;
                ctx->texSlots[i].tex = nil;
            }
            free(ctx->texSlots);
            ctx->texSlots = next;
            ctx->texCap = newCap;
        }
        slot = (uint32_t)ctx->texLen;
        ctx->texLen += 1u;
        ctx->texSlots[slot].tex = tex;
        ctx->texSlots[slot].gen = 1u;
        ctx->texSlots[slot].alive = 1u;
        ctx->texSlots[slot].width = w;
        ctx->texSlots[slot].height = h;
        ctx->texSlots[slot].filter = 0u;
        ctx->texSlots[slot].wrap = 0u;
        ctx->texSlots[slot].aniso = 0u;
        ctx->texSlots[slot].rt_owned = 0u;
        ctx->texSlots[slot].is_depth = 0u;
        ctx->texSlots[slot].is_compressed = 0u;
    }
    return ((uint64_t)gen << 32) | (uint64_t)slot;
}

static void sync_gpu_before_tex_mutate(FletchMacCtx *ctx) {
    if (ctx->currentCmdBuf != nil) {
        [ctx->currentCmdBuf commit];
        [ctx->currentCmdBuf waitUntilCompleted];
        ctx->currentCmdBuf = nil;
    }
    if (ctx->lastSubmittedCmdBuf != nil) {
        [ctx->lastSubmittedCmdBuf waitUntilCompleted];
        ctx->lastSubmittedCmdBuf = nil;
    }
}

static uint64_t mac_tex_create_impl(
    uint64_t handle,
    uint32_t w,
    uint32_t h,
    const uint8_t *rgba,
    size_t len,
    int32_t is_srgb
) {
    if (handle == 0u || w == 0u || h == 0u || rgba == NULL) {
        return 0u;
    }
    if ((size_t)w > (SIZE_MAX / 4u) / (size_t)h) {
        return 0u;
    }
    size_t needed = (size_t)w * (size_t)h * 4u;
    if (len < needed) {
        return 0u;
    }
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        MTLPixelFormat fmt = is_srgb ? MTLPixelFormatRGBA8Unorm_sRGB : MTLPixelFormatRGBA8Unorm;
        MTLTextureDescriptor *td =
            [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt
                                                             width:w
                                                            height:h
                                                         mipmapped:NO];
        td.usage = MTLTextureUsageShaderRead;
        id<MTLTexture> tex = [ctx->device newTextureWithDescriptor:td];
        if (tex == nil) {
            return 0u;
        }
        [tex replaceRegion:MTLRegionMake2D(0, 0, w, h)
               mipmapLevel:0
                 withBytes:rgba
               bytesPerRow:(size_t)w * 4u];
        return alloc_tex_slot(ctx, tex, w, h);
    }
}

uint64_t fletch_mac_tex_create(
    uint64_t handle,
    uint32_t w,
    uint32_t h,
    const uint8_t *rgba,
    size_t len
) {
    return mac_tex_create_impl(handle, w, h, rgba, len, 0);
}

uint64_t fletch_mac_tex_create_srgb(
    uint64_t handle,
    uint32_t w,
    uint32_t h,
    const uint8_t *rgba,
    size_t len
) {
    return mac_tex_create_impl(handle, w, h, rgba, len, 1);
}

static MTLPixelFormat metal_compressed_fmt(uint32_t fmt) {
    switch (fmt) {
        case 0u: return MTLPixelFormatRGBA8Unorm;
        case 1u: return MTLPixelFormatRGBA8Unorm_sRGB;
        case 2u: return MTLPixelFormatBC3_RGBA;
        case 3u: return MTLPixelFormatBC3_RGBA_sRGB;
        case 4u: return MTLPixelFormatBC7_RGBAUnorm;
        case 5u: return MTLPixelFormatBC7_RGBAUnorm_sRGB;
        case 6u: return MTLPixelFormatASTC_4x4_LDR;
        case 7u: return MTLPixelFormatASTC_4x4_sRGB;
        default: return MTLPixelFormatInvalid;
    }
}

static int32_t metal_fmt_is_block(uint32_t fmt) {
    return fmt >= 2u && fmt <= 7u;
}

static int32_t metal_fmt_is_bc(uint32_t fmt) {
    return fmt >= 2u && fmt <= 5u;
}

static int32_t metal_fmt_is_astc(uint32_t fmt) {
    return fmt == 6u || fmt == 7u;
}

int32_t fletch_mac_supports_compressed_texture(uint64_t handle, uint32_t fmt) {
    if (handle == 0u || fmt > 7u) return 0;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->device == nil) return 0;
        if (fmt <= 1u) return 1;
        if (metal_fmt_is_bc(fmt)) {
            if (@available(macOS 11.0, *)) {
                return [ctx->device supportsBCTextureCompression] ? 1 : 0;
            }
            return 1;
        }
        if (metal_fmt_is_astc(fmt)) {
            if (@available(macOS 11.0, *)) {
                return [ctx->device supportsFamily:MTLGPUFamilyApple1] ? 1 : 0;
            }
            return 0;
        }
        return 0;
    }
}

uint64_t fletch_mac_tex_create_compressed(
    uint64_t handle,
    uint32_t w,
    uint32_t h,
    uint32_t fmt,
    uint32_t mip_count,
    const uint8_t *mip_bytes,
    size_t total_len,
    const uint64_t *mip_offsets,
    size_t offsets_len,
    const uint64_t *mip_sizes,
    size_t sizes_len
) {
    if (handle == 0u || w == 0u || h == 0u || w > 16384u || h > 16384u || fmt > 7u) return 0u;
    if (mip_count == 0u || mip_count > 16u || mip_bytes == NULL || mip_offsets == NULL || mip_sizes == NULL) return 0u;
    uint32_t max_dim = w > h ? w : h;
    uint32_t max_mips = 1u;
    while (max_dim > 1u) { max_dim >>= 1u; max_mips += 1u; }
    if (mip_count > max_mips) return 0u;
    if (offsets_len < (size_t)mip_count || sizes_len < (size_t)mip_count) return 0u;
    if (!fletch_mac_supports_compressed_texture(handle, fmt)) return 0u;
    if (metal_fmt_is_block(fmt) && (((w & 3u) != 0u) || ((h & 3u) != 0u))) return 0u;
    MTLPixelFormat mfmt = metal_compressed_fmt(fmt);
    if (mfmt == MTLPixelFormatInvalid) return 0u;
    uint32_t is_blk = (uint32_t)metal_fmt_is_block(fmt);
    for (uint32_t lv = 0u; lv < mip_count; lv++) {
        uint32_t mw = (w >> lv) > 0u ? (w >> lv) : 1u;
        uint32_t mh = (h >> lv) > 0u ? (h >> lv) : 1u;
        size_t need = is_blk ? (size_t)((mw + 3u) / 4u) * (size_t)((mh + 3u) / 4u) * 16u : (size_t)mw * (size_t)mh * 4u;
        uint64_t off = mip_offsets[lv];
        uint64_t sz = mip_sizes[lv];
        if (off > (uint64_t)total_len || sz > (uint64_t)total_len - off || sz < (uint64_t)need) return 0u;
    }
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        MTLTextureDescriptor *td =
            [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:mfmt
                                                             width:w
                                                            height:h
                                                         mipmapped:(mip_count > 1u ? YES : NO)];
        td.mipmapLevelCount = mip_count;
        td.usage = MTLTextureUsageShaderRead;
        id<MTLTexture> tex = [ctx->device newTextureWithDescriptor:td];
        if (tex == nil) return 0u;
        for (uint32_t lv = 0u; lv < mip_count; lv++) {
            uint32_t mw = (w >> lv) > 0u ? (w >> lv) : 1u;
            uint32_t mh = (h >> lv) > 0u ? (h >> lv) : 1u;
            size_t bpr = is_blk ? (size_t)((mw + 3u) / 4u) * 16u : (size_t)mw * 4u;
            [tex replaceRegion:MTLRegionMake2D(0, 0, mw, mh)
                   mipmapLevel:lv
                     withBytes:(mip_bytes + (size_t)mip_offsets[lv])
                   bytesPerRow:bpr];
        }
        uint64_t packed = alloc_tex_slot(ctx, tex, w, h);
        if (packed != 0u && is_blk) {
            uint32_t slot = (uint32_t)(packed & 0xFFFFFFFFu);
            ctx->texSlots[slot].is_compressed = 1u;
        }
        return packed;
    }
}

static int32_t metal_upload_tex_region_and_regen_mips(
    FletchMacCtx *ctx,
    id<MTLTexture> tex,
    uint32_t x,
    uint32_t y,
    uint32_t w,
    uint32_t h,
    const uint8_t *rgba,
    size_t needed
) {
    NSUInteger bpr = (NSUInteger)w * 4u;
    if (tex.storageMode == MTLStorageModePrivate) {
        id<MTLBuffer> stg = [ctx->device newBufferWithBytes:rgba length:needed options:MTLResourceStorageModeShared];
        if (stg == nil) return 0;
        id<MTLCommandBuffer> cb = [ctx->queue commandBuffer];
        if (cb == nil) return 0;
        id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
        if (blit == nil) return 0;
        [blit copyFromBuffer:stg
                sourceOffset:0u
           sourceBytesPerRow:bpr
         sourceBytesPerImage:needed
                  sourceSize:MTLSizeMake(w, h, 1)
                   toTexture:tex
            destinationSlice:0u
            destinationLevel:0u
           destinationOrigin:MTLOriginMake(x, y, 0)];
        if (tex.mipmapLevelCount > 1u) {
            [blit generateMipmapsForTexture:tex];
        }
        [blit endEncoding];
        [cb commit];
        [cb waitUntilCompleted];
        return (cb.status == MTLCommandBufferStatusCompleted) ? 1 : 0;
    }
    [tex replaceRegion:MTLRegionMake2D(x, y, w, h)
           mipmapLevel:0
             withBytes:rgba
           bytesPerRow:bpr];
    if (tex.mipmapLevelCount > 1u) {
        id<MTLCommandBuffer> cb = [ctx->queue commandBuffer];
        if (cb == nil) return 0;
        id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
        if (blit == nil) return 0;
        [blit generateMipmapsForTexture:tex];
        [blit endEncoding];
        [cb commit];
        [cb waitUntilCompleted];
        return (cb.status == MTLCommandBufferStatusCompleted) ? 1 : 0;
    }
    return 1;
}

int32_t fletch_mac_tex_update(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const uint8_t *rgba,
    size_t len
) {
    if (handle == 0u || gen == 0u || rgba == NULL) return 0;
    (void)fletch_mac_flush_2d(handle);
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if ((size_t)slot >= ctx->texLen) return 0;
        FletchTexSlot *s = &ctx->texSlots[slot];
        if (!s->alive || s->gen != gen || s->tex == nil || s->rt_owned || s->is_compressed) return 0;
        size_t needed = (size_t)s->width * (size_t)s->height * 4u;
        if (len < needed) return 0;
        sync_gpu_before_tex_mutate(ctx);
        return metal_upload_tex_region_and_regen_mips(ctx, s->tex, 0u, 0u, s->width, s->height, rgba, needed);
    }
}

int32_t fletch_mac_tex_update_rec(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t x,
    uint32_t y,
    uint32_t w,
    uint32_t h,
    const uint8_t *rgba,
    size_t len
) {
    if (handle == 0u || gen == 0u || rgba == NULL || w == 0u || h == 0u) return 0;
    (void)fletch_mac_flush_2d(handle);
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if ((size_t)slot >= ctx->texLen) return 0;
        FletchTexSlot *s = &ctx->texSlots[slot];
        if (!s->alive || s->gen != gen || s->tex == nil || s->rt_owned || s->is_compressed) return 0;
        if (x > s->width || w > s->width - x || y > s->height || h > s->height - y) return 0;
        size_t needed = (size_t)w * (size_t)h * 4u;
        if (len < needed) return 0;
        sync_gpu_before_tex_mutate(ctx);
        return metal_upload_tex_region_and_regen_mips(ctx, s->tex, x, y, w, h, rgba, needed);
    }
}

void fletch_mac_tex_set_filter(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t filter) {
    if (handle == 0u || gen == 0u) return;
    (void)fletch_mac_flush_2d(handle);
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    if ((size_t)slot >= ctx->texLen) return;
    FletchTexSlot *s = &ctx->texSlots[slot];
    if (!s->alive || s->gen != gen || s->is_depth) return;
    s->filter = (uint8_t)(filter <= 2u ? filter : 1u);
}

int32_t fletch_mac_tex_gen_mipmaps(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    (void)fletch_mac_flush_2d(handle);
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if ((size_t)slot >= ctx->texLen) return 0;
        FletchTexSlot *s = &ctx->texSlots[slot];
        if (!s->alive || s->gen != gen || s->tex == nil || s->rt_owned) return 0;
        if (s->is_compressed) return (s->tex.mipmapLevelCount > 1u) ? 1 : 0;
        if (s->width <= 1u && s->height <= 1u) return 1;
        sync_gpu_before_tex_mutate(ctx);
        id<MTLTexture> src = s->tex;
        id<MTLTexture> target = src;
        if (src.mipmapLevelCount <= 1u) {
            uint32_t maxDim = (s->width > s->height) ? s->width : s->height;
            NSUInteger mips = 1u;
            while (maxDim > 1u) { maxDim >>= 1u; mips += 1u; }
            MTLTextureDescriptor *md =
                [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:src.pixelFormat
                                                                 width:s->width
                                                                height:s->height
                                                             mipmapped:YES];
            md.mipmapLevelCount = mips;
            md.storageMode = MTLStorageModePrivate;
            md.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
            target = [ctx->device newTextureWithDescriptor:md];
            if (target == nil) return 0;
            id<MTLCommandBuffer> cb = [ctx->queue commandBuffer];
            if (cb == nil) return 0;
            id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
            if (blit == nil) return 0;
            [blit copyFromTexture:src
                      sourceSlice:0
                      sourceLevel:0
                     sourceOrigin:MTLOriginMake(0, 0, 0)
                       sourceSize:MTLSizeMake(s->width, s->height, 1)
                        toTexture:target
                 destinationSlice:0
                 destinationLevel:0
                destinationOrigin:MTLOriginMake(0, 0, 0)];
            [blit generateMipmapsForTexture:target];
            [blit endEncoding];
            [cb commit];
            [cb waitUntilCompleted];
            if (cb.status != MTLCommandBufferStatusCompleted) return 0;
            s->tex = target;
            return 1;
        }
        id<MTLCommandBuffer> cb = [ctx->queue commandBuffer];
        if (cb == nil) return 0;
        id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
        if (blit == nil) return 0;
        [blit generateMipmapsForTexture:target];
        [blit endEncoding];
        [cb commit];
        [cb waitUntilCompleted];
        return (cb.status == MTLCommandBufferStatusCompleted) ? 1 : 0;
    }
}

void fletch_mac_tex_set_wrap(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t wrap) {
    if (handle == 0u || gen == 0u) return;
    (void)fletch_mac_flush_2d(handle);
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    if ((size_t)slot >= ctx->texLen) return;
    FletchTexSlot *s = &ctx->texSlots[slot];
    if (!s->alive || s->gen != gen) return;
    s->wrap = (uint8_t)(wrap & 1u);
}

static uint8_t fletch_aniso_bucket(uint32_t max_aniso) {
    if (max_aniso >= 16u) return 4u;
    if (max_aniso >= 8u) return 3u;
    if (max_aniso >= 4u) return 2u;
    if (max_aniso >= 2u) return 1u;
    return 0u;
}

void fletch_mac_tex_set_anisotropy(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t max_anisotropy) {
    if (handle == 0u || gen == 0u) return;
    (void)fletch_mac_flush_2d(handle);
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    if ((size_t)slot >= ctx->texLen) return;
    FletchTexSlot *s = &ctx->texSlots[slot];
    if (!s->alive || s->gen != gen || s->is_depth) return;
    s->aniso = fletch_aniso_bucket(max_anisotropy);
}

static int32_t tex_destroy_internal(uint64_t handle, uint32_t slot, uint32_t gen, int32_t allow_rt_owned);

uint64_t fletch_mac_rt_create(uint64_t handle, uint32_t w, uint32_t h) {
    return fletch_mac_rt_create_ex(handle, w, h, 1u, 0);
}

uint64_t fletch_mac_rt_create_msaa(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples) {
    return fletch_mac_rt_create_ex(handle, w, h, samples, 0);
}

uint64_t fletch_mac_rt_create_ex(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples, int32_t hdr) {
    if (handle == 0u || w == 0u || h == 0u) return 0u;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        BOOL useHdr = (hdr != 0);
        MTLPixelFormat colorFmt = useHdr ? MTLPixelFormatRGBA16Float : MTLPixelFormatRGBA8Unorm;
        id<MTLRenderPipelineState> msaaProbe = useHdr ? ctx->pipeline2dMsaaHdr[0] : ctx->pipeline2dMsaa[0];
        uint32_t msaa = (samples >= 2u && [ctx->device supportsTextureSampleCount:4] && msaaProbe != nil) ? 4u : 1u;
        MTLTextureDescriptor *td =
            [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:colorFmt
                                                             width:w
                                                            height:h
                                                         mipmapped:NO];
        td.storageMode = MTLStorageModePrivate;
        td.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
        id<MTLTexture> colorTex = [ctx->device newTextureWithDescriptor:td];
        if (colorTex == nil) return 0u;

        MTLTextureDescriptor *dd =
            [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
                                                             width:w
                                                            height:h
                                                         mipmapped:NO];
        dd.storageMode = MTLStorageModePrivate;
        dd.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
        id<MTLTexture> depthTex = [ctx->device newTextureWithDescriptor:dd];
        if (depthTex == nil) return 0u;

        id<MTLTexture> msaaColor = nil;
        id<MTLTexture> msaaDepth = nil;
        if (msaa > 1u) {
            MTLTextureDescriptor *mc =
                [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:colorFmt
                                                                 width:w
                                                                height:h
                                                             mipmapped:NO];
            mc.textureType = MTLTextureType2DMultisample;
            mc.sampleCount = msaa;
            mc.storageMode = MTLStorageModePrivate;
            mc.usage = MTLTextureUsageRenderTarget;
            msaaColor = [ctx->device newTextureWithDescriptor:mc];

            MTLTextureDescriptor *md =
                [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
                                                                 width:w
                                                                height:h
                                                             mipmapped:NO];
            md.textureType = MTLTextureType2DMultisample;
            md.sampleCount = msaa;
            md.storageMode = MTLStorageModePrivate;
            md.usage = MTLTextureUsageRenderTarget;
            msaaDepth = [ctx->device newTextureWithDescriptor:md];
            if (msaaColor == nil || msaaDepth == nil) {
                msaa = 1u;
                msaaColor = nil;
                msaaDepth = nil;
            }
        }

        uint64_t packedTex = alloc_tex_slot(ctx, colorTex, w, h);
        if (packedTex == 0u) return 0u;
        uint32_t ts = (uint32_t)(packedTex & 0xFFFFFFFFu);
        uint32_t tg = (uint32_t)(packedTex >> 32);
        ctx->texSlots[ts].rt_owned = 1u;
        if (useHdr) ctx->texSlots[ts].filter = 1u;

        uint64_t packedDepth = alloc_tex_slot(ctx, depthTex, w, h);
        if (packedDepth == 0u) {
            (void)tex_destroy_internal(handle, ts, tg, 1);
            return 0u;
        }
        uint32_t ds = (uint32_t)(packedDepth & 0xFFFFFFFFu);
        uint32_t dg = (uint32_t)(packedDepth >> 32);
        ctx->texSlots[ds].rt_owned = 1u;
        ctx->texSlots[ds].is_depth = 1u;
        ctx->texSlots[ds].filter = 0u;

        uint32_t rtSlot = 0u;
        uint32_t rtGen = 1u;
        if (ctx->rtFreeLen > 0u) {
            ctx->rtFreeLen -= 1u;
            rtSlot = ctx->rtFree[ctx->rtFreeLen];
            rtGen = ctx->rtSlots[rtSlot].gen;
        } else {
            if (ctx->rtLen >= ctx->rtCap) {
                size_t newCap = ctx->rtCap * 2u;
                FletchRtSlot *next = calloc(newCap, sizeof(FletchRtSlot));
                if (next == NULL) {
                    (void)tex_destroy_internal(handle, ts, tg, 1);
                    (void)tex_destroy_internal(handle, ds, dg, 1);
                    return 0u;
                }
                for (size_t i = 0; i < ctx->rtCap; i++) {
                    next[i] = ctx->rtSlots[i];
                    ctx->rtSlots[i].depthTex = nil;
                    ctx->rtSlots[i].msaaColorTex = nil;
                    ctx->rtSlots[i].msaaDepthTex = nil;
                }
                free(ctx->rtSlots);
                ctx->rtSlots = next;
                ctx->rtCap = newCap;
            }
            rtSlot = (uint32_t)ctx->rtLen;
            ctx->rtLen += 1u;
            rtGen = 1u;
        }
        ctx->rtSlots[rtSlot].depthTex = depthTex;
        ctx->rtSlots[rtSlot].msaaColorTex = msaaColor;
        ctx->rtSlots[rtSlot].msaaDepthTex = msaaDepth;
        ctx->rtSlots[rtSlot].msaaSamples = msaa;
        ctx->rtSlots[rtSlot].tex_slot = ts;
        ctx->rtSlots[rtSlot].tex_gen = tg;
        ctx->rtSlots[rtSlot].depth_tex_slot = ds;
        ctx->rtSlots[rtSlot].depth_tex_gen = dg;
        ctx->rtSlots[rtSlot].hdr = useHdr ? 1u : 0u;
        ctx->rtSlots[rtSlot].gen = rtGen;
        ctx->rtSlots[rtSlot].alive = 1u;
        ctx->rtSlots[rtSlot].width = w;
        ctx->rtSlots[rtSlot].height = h;
        ctx->rtSlots[rtSlot].pendingClear = YES;
        ctx->rtSlots[rtSlot].pendingDepthClear = YES;
        ctx->rtSlots[rtSlot].clearColor = MTLClearColorMake(0.0, 0.0, 0.0, 0.0);
        return ((uint64_t)rtGen << 32) | (uint64_t)rtSlot;
    }
}

uint64_t fletch_mac_rt_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0u;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    if ((size_t)rt_slot >= ctx->rtLen) return 0u;
    FletchRtSlot *rt = &ctx->rtSlots[rt_slot];
    if (!rt->alive || rt->gen != rt_gen) return 0u;
    return ((uint64_t)rt->tex_gen << 32) | (uint64_t)rt->tex_slot;
}

uint64_t fletch_mac_rt_depth_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0u;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    if ((size_t)rt_slot >= ctx->rtLen) return 0u;
    FletchRtSlot *rt = &ctx->rtSlots[rt_slot];
    if (!rt->alive || rt->gen != rt_gen) return 0u;
    return ((uint64_t)rt->depth_tex_gen << 32) | (uint64_t)rt->depth_tex_slot;
}

int32_t fletch_mac_rt_valid(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    if ((size_t)rt_slot >= ctx->rtLen) return 0;
    return (ctx->rtSlots[rt_slot].alive && ctx->rtSlots[rt_slot].gen == rt_gen) ? 1 : 0;
}

int32_t fletch_mac_rt_copy_depth(uint64_t handle, uint32_t src_slot, uint32_t src_gen, uint32_t dst_slot, uint32_t dst_gen) {
    if (handle == 0u || src_gen == 0u || dst_gen == 0u || src_slot == dst_slot) return 0;
    if (!fletch_mac_flush_2d(handle)) return 0;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if ((size_t)src_slot >= ctx->rtLen || (size_t)dst_slot >= ctx->rtLen) return 0;
        FletchRtSlot *src = &ctx->rtSlots[src_slot];
        FletchRtSlot *dst = &ctx->rtSlots[dst_slot];
        if (!src->alive || src->gen != src_gen || !dst->alive || dst->gen != dst_gen) return 0;
        if (src->width == 0u || src->height == 0u || src->width != dst->width || src->height != dst->height) return 0;
        for (int32_t si = 0; si < ctx->rtDepth; si++) {
            if (ctx->rtStack[si] == (int32_t)src_slot || ctx->rtStack[si] == (int32_t)dst_slot) return 0;
        }
        if (src->depthTex == nil || dst->depthTex == nil) return 0;
        if (dst->msaaSamples > 1u) return 0;
        BOOL createdBuf = NO;
        if (ctx->currentCmdBuf == nil) {
            ctx->currentCmdBuf = [ctx->queue commandBuffer];
            createdBuf = (ctx->currentCmdBuf != nil);
        }
        if (ctx->currentCmdBuf == nil) return 0;
        id<MTLBlitCommandEncoder> blit = [ctx->currentCmdBuf blitCommandEncoder];
        if (blit == nil) {
            if (createdBuf) ctx->currentCmdBuf = nil;
            return 0;
        }
        [blit copyFromTexture:src->depthTex
                  sourceSlice:0
                  sourceLevel:0
                 sourceOrigin:MTLOriginMake(0, 0, 0)
                   sourceSize:MTLSizeMake(src->width, src->height, 1)
                    toTexture:dst->depthTex
             destinationSlice:0
             destinationLevel:0
            destinationOrigin:MTLOriginMake(0, 0, 0)];
        [blit endEncoding];
        if (dst->msaaSamples <= 1u) dst->pendingDepthClear = NO;
        return 1;
    }
}

int32_t fletch_mac_rt_destroy(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0;
    (void)fletch_mac_flush_2d(handle);
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if ((size_t)rt_slot >= ctx->rtLen) return 0;
        FletchRtSlot *rt = &ctx->rtSlots[rt_slot];
        if (!rt->alive || rt->gen != rt_gen) return 0;
        for (int32_t si = 0; si < ctx->rtDepth; si++) {
            if (ctx->rtStack[si] == (int32_t)rt_slot) return 0;
        }
        sync_gpu_before_tex_mutate(ctx);
        (void)tex_destroy_internal(handle, rt->tex_slot, rt->tex_gen, 1);
        if (rt->depth_tex_gen != 0u) {
            (void)tex_destroy_internal(handle, rt->depth_tex_slot, rt->depth_tex_gen, 1);
        }
        rt->depth_tex_slot = 0u;
        rt->depth_tex_gen = 0u;
        rt->hdr = 0u;
        rt->depthTex = nil;
        rt->msaaColorTex = nil;
        rt->msaaDepthTex = nil;
        rt->msaaSamples = 1u;
        rt->alive = 0u;
        rt->gen = (rt->gen == UINT32_MAX) ? 1u : (rt->gen + 1u);
        if (ctx->rtFreeLen >= ctx->rtFreeCap) {
            size_t newCap = ctx->rtFreeCap * 2u;
            uint32_t *next = realloc(ctx->rtFree, newCap * sizeof(uint32_t));
            if (next != NULL) {
                ctx->rtFree = next;
                ctx->rtFreeCap = newCap;
            } else {
                return 1;
            }
        }
        ctx->rtFree[ctx->rtFreeLen] = rt_slot;
        ctx->rtFreeLen += 1u;
        return 1;
    }
}

int32_t fletch_mac_rt_begin(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0;
    if (!fletch_mac_flush_2d(handle)) {
        fletch_mac_clear_2d(handle);
        return 0;
    }
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    if ((size_t)rt_slot >= ctx->rtLen || ctx->rtDepth >= 4) return 0;
    FletchRtSlot *rt = &ctx->rtSlots[rt_slot];
    if (!rt->alive || rt->gen != rt_gen) return 0;
    ctx->rtStack[ctx->rtDepth] = (int32_t)rt_slot;
    ctx->rtDepth += 1;
    return 1;
}

int32_t fletch_mac_rt_end(uint64_t handle) {
    if (handle == 0u) return 0;
    int32_t flushOk = fletch_mac_flush_2d(handle);
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    if (ctx->rtDepth <= 0) return 0;
    if (!flushOk) {
        fletch_mac_clear_2d(handle);
        int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
        if (rti >= 0 && (size_t)rti < ctx->rtLen) {
            ctx->rtSlots[rti].pendingClear = NO;
            ctx->rtSlots[rti].pendingDepthClear = NO;
        }
        ctx->rtDepth -= 1;
        return 0;
    }
    // Flush an empty clear if the RT was opened and cleared without emitting geometry.
    if (active_pending_clear(ctx)) {
        BOOL okClear = NO;
        @autoreleasepool {
            okClear = encode_empty_clear(ctx);
        }
        if (!okClear) {
            int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
            if (rti >= 0 && (size_t)rti < ctx->rtLen) {
                ctx->rtSlots[rti].pendingClear = NO;
                ctx->rtSlots[rti].pendingDepthClear = NO;
            }
            ctx->rtDepth -= 1;
            return 0;
        }
    }
    int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
    if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive &&
        ctx->rtSlots[rti].msaaSamples > 1u && ctx->rtSlots[rti].msaaColorTex != nil) {
        BOOL okResolve = YES;
        @autoreleasepool {
            FletchRtSlot *rt = &ctx->rtSlots[rti];
            id<MTLTexture> resolveTex = ((size_t)rt->tex_slot < ctx->texLen &&
                                         ctx->texSlots[rt->tex_slot].alive &&
                                         ctx->texSlots[rt->tex_slot].gen == rt->tex_gen)
                                            ? ctx->texSlots[rt->tex_slot].tex
                                            : nil;
            if (resolveTex != nil) {
                BOOL createdResolveBuf = NO;
                if (ctx->currentCmdBuf == nil) {
                    ctx->currentCmdBuf = [ctx->queue commandBuffer];
                    createdResolveBuf = (ctx->currentCmdBuf != nil);
                }
                if (ctx->currentCmdBuf == nil) {
                    okResolve = NO;
                } else {
                    MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
                    rp.colorAttachments[0].texture = rt->msaaColorTex;
                    rp.colorAttachments[0].resolveTexture = resolveTex;
                    rp.colorAttachments[0].loadAction = MTLLoadActionLoad;
                    rp.colorAttachments[0].storeAction = MTLStoreActionMultisampleResolve;
                    if (rt->msaaDepthTex != nil && rt->depthTex != nil) {
                        rp.depthAttachment.texture = rt->msaaDepthTex;
                        rp.depthAttachment.resolveTexture = rt->depthTex;
                        rp.depthAttachment.depthResolveFilter = MTLMultisampleDepthResolveFilterSample0;
                        rp.depthAttachment.loadAction = MTLLoadActionLoad;
                        rp.depthAttachment.storeAction = MTLStoreActionMultisampleResolve;
                    }
                    id<MTLRenderCommandEncoder> enc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:rp];
                    if (enc == nil) {
                        if (createdResolveBuf) {
                            ctx->currentCmdBuf = nil;
                        }
                        okResolve = NO;
                    } else {
                        [enc endEncoding];
                    }
                }
            }
        }
        if (!okResolve) {
            ctx->rtDepth -= 1;
            return 0;
        }
    }
    ctx->rtDepth -= 1;
    return 1;
}

void fletch_mac_rt_pop_discard(uint64_t handle) {
    if (handle == 0u) return;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    if (ctx->rtDepth <= 0) return;
    int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
    if (rti >= 0 && (size_t)rti < ctx->rtLen) {
        ctx->rtSlots[rti].pendingClear = NO;
        ctx->rtSlots[rti].pendingDepthClear = NO;
    }
    ctx->rtDepth -= 1;
}

void fletch_mac_abort_frame(uint64_t handle) {
    if (handle == 0u) return;
    @autoreleasepool {
        fletch_mac_clear_2d(handle);
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        while (ctx->rtDepth > 0) {
            fletch_mac_rt_pop_discard(handle);
        }
        ctx->currentCmdBuf = nil;
        ctx->currentDrawable = nil;
        if (!ctx->offscreen && ctx->semAcquired && ctx->frameSem != nil) {
            dispatch_semaphore_signal(ctx->frameSem);
            ctx->semAcquired = NO;
        }
        ctx->frameOpen = NO;
        ctx->pendingClear = NO;
        ctx->pendingDepthClear = NO;
        ctx->hasSubmitted = NO;
        ctx->shadowActive = NO;
        ctx->shadowPendingClear = NO;
        ctx->env3d.shadow_params[0] = 0.0f;
    }
}

uint64_t fletch_mac_shader_create(uint64_t handle, const uint8_t *msl_src, size_t msl_len) {
    if (handle == 0u || msl_src == NULL || msl_len == 0u) return 0u;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        NSString *src = [[NSString alloc] initWithBytes:msl_src length:msl_len encoding:NSUTF8StringEncoding];
        if (src == nil) return 0u;
        MTLCompileOptions *opts = [[MTLCompileOptions alloc] init];
        if (@available(macOS 15.0, *)) {
            opts.mathMode = MTLMathModeSafe;
        } else {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
            opts.fastMathEnabled = NO;
#pragma clang diagnostic pop
        }
        NSError *err = nil;
        id<MTLLibrary> lib = [ctx->device newLibraryWithSource:src options:opts error:&err];
        if (lib == nil) return 0u;
        id<MTLFunction> vs = [lib newFunctionWithName:@"shader_vs"];
        id<MTLFunction> fs = [lib newFunctionWithName:@"shader_fs"];
        if (vs == nil || fs == nil) return 0u;

        MTLPixelFormat mainFmt = ctx->offscreen ? MTLPixelFormatRGBA8Unorm : MTLPixelFormatBGRA8Unorm;
        MTLPixelFormat fmts[3] = { mainFmt, MTLPixelFormatRGBA8Unorm, MTLPixelFormatRGBA16Float };
        id<MTLRenderPipelineState> psos[3][4];
        for (int f = 0; f < 3; f++) {
            for (uint32_t b = 0u; b < 4u; b++) {
                MTLRenderPipelineDescriptor *desc = [[MTLRenderPipelineDescriptor alloc] init];
                desc.vertexFunction = vs;
                desc.fragmentFunction = fs;
                desc.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
                MTLRenderPipelineColorAttachmentDescriptor *att = desc.colorAttachments[0];
                att.pixelFormat = fmts[f];
                configure_blend(att, b);
                psos[f][b] = [ctx->device newRenderPipelineStateWithDescriptor:desc error:&err];
                if (psos[f][b] == nil) {
                    return 0u;
                }
            }
        }
        id<MTLRenderPipelineState> psosMsaa[4] = { nil, nil, nil, nil };
        id<MTLRenderPipelineState> psosMsaaHdr[4] = { nil, nil, nil, nil };
        if ([ctx->device supportsTextureSampleCount:4]) {
            for (uint32_t b = 0u; b < 4u; b++) {
                MTLRenderPipelineDescriptor *desc = [[MTLRenderPipelineDescriptor alloc] init];
                desc.vertexFunction = vs;
                desc.fragmentFunction = fs;
                desc.rasterSampleCount = 4u;
                desc.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
                MTLRenderPipelineColorAttachmentDescriptor *att = desc.colorAttachments[0];
                att.pixelFormat = MTLPixelFormatRGBA8Unorm;
                configure_blend(att, b);
                psosMsaa[b] = [ctx->device newRenderPipelineStateWithDescriptor:desc error:&err];
                att.pixelFormat = MTLPixelFormatRGBA16Float;
                psosMsaaHdr[b] = [ctx->device newRenderPipelineStateWithDescriptor:desc error:&err];
            }
        }
        uint32_t slot = 0u;
        uint32_t gen = 1u;
        if (ctx->shaderFreeLen > 0u) {
            ctx->shaderFreeLen -= 1u;
            slot = ctx->shaderFree[ctx->shaderFreeLen];
            gen = ctx->shaderSlots[slot].gen;
        } else {
            if (ctx->shaderLen >= ctx->shaderCap) {
                size_t newCap = ctx->shaderCap * 2u;
                FletchShaderSlot *next = calloc(newCap, sizeof(FletchShaderSlot));
                if (next == NULL) return 0u;
                for (size_t i = 0; i < ctx->shaderCap; i++) {
                    next[i] = ctx->shaderSlots[i];
                    for (int f = 0; f < 3; f++) {
                        for (int b = 0; b < 4; b++) ctx->shaderSlots[i].pso[f][b] = nil;
                    }
                    for (int b = 0; b < 4; b++) {
                        ctx->shaderSlots[i].psoMsaa[b] = nil;
                        ctx->shaderSlots[i].psoMsaaHdr[b] = nil;
                    }
                }
                free(ctx->shaderSlots);
                ctx->shaderSlots = next;
                ctx->shaderCap = newCap;
            }
            slot = (uint32_t)ctx->shaderLen;
            ctx->shaderLen += 1u;
            gen = 1u;
        }
        for (int f = 0; f < 3; f++) {
            for (int b = 0; b < 4; b++) {
                ctx->shaderSlots[slot].pso[f][b] = psos[f][b];
            }
        }
        for (int b = 0; b < 4; b++) {
            ctx->shaderSlots[slot].psoMsaa[b] = psosMsaa[b];
            ctx->shaderSlots[slot].psoMsaaHdr[b] = psosMsaaHdr[b];
        }
        ctx->shaderSlots[slot].gen = gen;
        ctx->shaderSlots[slot].alive = 1u;
        return ((uint64_t)gen << 32) | (uint64_t)slot;
    }
}

int32_t fletch_mac_shader_destroy(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    (void)fletch_mac_flush_2d(handle);
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if ((size_t)slot >= ctx->shaderLen) return 0;
        FletchShaderSlot *ss = &ctx->shaderSlots[slot];
        if (!ss->alive || ss->gen != gen) return 0;
        sync_gpu_before_tex_mutate(ctx);
        for (int f = 0; f < 3; f++) {
            for (int b = 0; b < 4; b++) ss->pso[f][b] = nil;
        }
        for (int b = 0; b < 4; b++) {
            ss->psoMsaa[b] = nil;
            ss->psoMsaaHdr[b] = nil;
        }
        ss->alive = 0u;
        ss->gen = (ss->gen == UINT32_MAX) ? 1u : (ss->gen + 1u);
        if (ctx->shaderFreeLen >= ctx->shaderFreeCap) {
            size_t newCap = ctx->shaderFreeCap * 2u;
            uint32_t *next = realloc(ctx->shaderFree, newCap * sizeof(uint32_t));
            if (next != NULL) {
                ctx->shaderFree = next;
                ctx->shaderFreeCap = newCap;
            } else {
                return 1;
            }
        }
        ctx->shaderFree[ctx->shaderFreeLen] = slot;
        ctx->shaderFreeLen += 1u;
        return 1;
    }
}

int32_t fletch_mac_shader_draw_tex_depth(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    uint32_t depth_slot,
    uint32_t depth_gen,
    const uint8_t *frame_bytes,
    size_t frame_len,
    const uint8_t *params_bytes,
    size_t params_len,
    int32_t has_dst,
    float dst_x,
    float dst_y,
    float dst_w,
    float dst_h,
    float time_sec,
    float seed
) {
    (void)time_sec; (void)seed;
    if (handle == 0u || gen == 0u || frame_bytes == NULL || frame_len < 32u) return 0;
    if (!fletch_mac_flush_2d(handle)) {
        fletch_mac_clear_2d(handle);
        return 0;
    }
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if ((size_t)slot >= ctx->shaderLen) return 0;
        FletchShaderSlot *ss = &ctx->shaderSlots[slot];
        if (!ss->alive || ss->gen != gen) return 0;
        id<MTLTexture> target = active_target_texture(ctx);
        id<MTLTexture> depth = ensure_depth_texture(ctx, target);
        if (target == nil || depth == nil) return 0;
        if (params_bytes != NULL && params_len > 4096u) return 0;
        BOOL useExtra = (has_dst != 0);
        int32_t ex = 0, ey = 0, ew = 0, eh = 0;
        if (useExtra) {
            if (!isfinite(dst_x) || !isfinite(dst_y) || !isfinite(dst_w) || !isfinite(dst_h) || dst_w <= 0.0f || dst_h <= 0.0f) {
                return 1;
            }
            float clx = fmaxf(-1000000.0f, fminf(1000000.0f, dst_x));
            float cly = fmaxf(-1000000.0f, fminf(1000000.0f, dst_y));
            float clw = fminf(1000000.0f, dst_w);
            float clh = fminf(1000000.0f, dst_h);
            ex = (int32_t)clx; ey = (int32_t)cly;
            ew = (int32_t)(clw + 0.5f); eh = (int32_t)(clh + 0.5f);
        }
        BOOL createdBuf = NO;
        if (ctx->currentCmdBuf == nil) {
            ctx->currentCmdBuf = [ctx->queue commandBuffer];
            createdBuf = (ctx->currentCmdBuf != nil);
        }
        if (ctx->currentCmdBuf == nil) return 0;
        MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
        rp.colorAttachments[0].texture = target;
        rp.colorAttachments[0].loadAction = active_pending_clear(ctx) ? MTLLoadActionClear : MTLLoadActionLoad;
        rp.colorAttachments[0].storeAction = MTLStoreActionStore;
        rp.colorAttachments[0].clearColor = active_clear_color(ctx);
        rp.depthAttachment.texture = depth;
        rp.depthAttachment.loadAction = active_pending_depth_clear(ctx) ? MTLLoadActionClear : MTLLoadActionLoad;
        rp.depthAttachment.storeAction = MTLStoreActionStore;
        rp.depthAttachment.clearDepth = 1.0;

        id<MTLRenderCommandEncoder> enc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:rp];
        if (enc == nil) {
            if (createdBuf) ctx->currentCmdBuf = nil;
            return 0;
        }
        uint32_t fi = active_format_index(ctx);
        uint32_t bi = ctx->blendMode & 3u;
        uint32_t msaa = active_msaa_samples(ctx);
        id<MTLRenderPipelineState> msaaSh = active_is_hdr(ctx) ? ss->psoMsaaHdr[bi] : ss->psoMsaa[bi];
        id<MTLRenderPipelineState> shPso = (msaa > 1u && msaaSh != nil) ? msaaSh : ss->pso[fi][bi];
        [enc setRenderPipelineState:shPso];
        [enc setDepthStencilState:ctx->depthState2d];
        [enc setCullMode:MTLCullModeNone];
        BOOL drawOk = apply_scissor_rect(ctx, enc, target, useExtra, ex, ey, ew, eh);
        if (drawOk) {
            uint8_t dummyParams[16] = {0};
            id<MTLSamplerState> srcSamp = nil;
            id<MTLTexture> srcTex = lookup_texture_and_sampler(ctx, tex_slot, tex_gen, &srcSamp);
            if (srcTex == target || is_active_rt_tex_slot(ctx, tex_slot, tex_gen)) {
                srcTex = ctx->whiteTex;
                srcSamp = ctx->samplers[0];
            }
            id<MTLTexture> dTex = ctx->dummyShadowTex;
            if (depth_gen != 0u && (size_t)depth_slot < ctx->texLen && !is_active_rt_tex_slot(ctx, depth_slot, depth_gen)) {
                FletchTexSlot *ds = &ctx->texSlots[depth_slot];
                if (ds->alive && ds->gen == depth_gen && ds->is_depth && ds->tex != nil && ds->tex != depth) {
                    dTex = ds->tex;
                }
            }
            float frameFixed[8];
            memcpy(frameFixed, frame_bytes, 32u);
            frameFixed[0] = (float)target.width;
            frameFixed[1] = (float)target.height;
            frameFixed[3] = active_backing_scale(ctx);
            [enc setFragmentBytes:frameFixed length:32u atIndex:0];
            if (params_bytes != NULL && params_len >= 16u) {
                [enc setFragmentBytes:params_bytes length:params_len atIndex:1];
            } else {
                [enc setFragmentBytes:dummyParams length:16u atIndex:1];
            }
            [enc setFragmentTexture:srcTex atIndex:0];
            [enc setFragmentSamplerState:srcSamp atIndex:0];
            [enc setFragmentTexture:dTex atIndex:1];
            [enc setFragmentSamplerState:ctx->samplers[0] atIndex:1];
            id<MTLTexture> shTex = (!ctx->shadowActive && ctx->env3d.shadow_params[0] > 0.5f && ctx->shadowTex != nil) ? ctx->shadowTex : ctx->dummyShadowTex;
            [enc setFragmentTexture:shTex atIndex:2];
            [enc setFragmentSamplerState:ctx->samplers[0] atIndex:2];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        }
        [enc endEncoding];
        mark_active_cleared(ctx);
        return 1;
    }
}

int32_t fletch_mac_shader_draw_tex(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    const uint8_t *frame_bytes,
    size_t frame_len,
    const uint8_t *params_bytes,
    size_t params_len,
    int32_t has_dst,
    float dst_x,
    float dst_y,
    float dst_w,
    float dst_h,
    float time_sec,
    float seed
) {
    return fletch_mac_shader_draw_tex_depth(
        handle, slot, gen, tex_slot, tex_gen, 0u, 0u, frame_bytes, frame_len, params_bytes, params_len,
        has_dst, dst_x, dst_y, dst_w, dst_h, time_sec, seed
    );
}

int32_t fletch_mac_shader_draw(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const uint8_t *frame_bytes,
    size_t frame_len,
    const uint8_t *params_bytes,
    size_t params_len,
    int32_t has_dst,
    float dst_x,
    float dst_y,
    float dst_w,
    float dst_h,
    float time_sec,
    float seed
) {
    return fletch_mac_shader_draw_tex(
        handle, slot, gen, 0u, 0u, frame_bytes, frame_len, params_bytes, params_len,
        has_dst, dst_x, dst_y, dst_w, dst_h, time_sec, seed
    );
}

void fletch_mac_set_blend_mode(uint64_t handle, uint32_t mode) {
    if (handle == 0u) return;
    (void)fletch_mac_flush_2d(handle);
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    ctx->blendMode = mode & 3u;
}

void fletch_mac_set_render_state_3d(uint64_t handle, uint32_t depth_test, uint32_t depth_write, uint32_t cull_mode) {
    if (handle == 0u) return;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    ctx->depthTest3d = (depth_test <= 2u) ? depth_test : 0u;
    ctx->depthWrite3d = (depth_write != 0u) ? 1u : 0u;
    ctx->cullMode3d = (cull_mode <= 2u) ? cull_mode : 0u;
}

void fletch_mac_set_scissor(uint64_t handle, int32_t enabled, int32_t x, int32_t y, int32_t w, int32_t h) {
    if (handle == 0u) return;
    (void)fletch_mac_flush_2d(handle);
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    ctx->scissorEnabled = (enabled != 0);
    ctx->scissorX = x;
    ctx->scissorY = y;
    ctx->scissorW = w;
    ctx->scissorH = h;
}

int32_t fletch_mac_clear_active(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (handle == 0u) return 0;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    if (ctx->rtDepth > 0) {
        ctx->stagedVertCount = 0u;
        ctx->stagedIndexCount = 0u;
        ctx->stagedCmdLen = 0u;
        FletchRtSlot *rt = &ctx->rtSlots[ctx->rtStack[ctx->rtDepth - 1]];
        rt->clearColor = MTLClearColorMake((double)r / 255.0, (double)g / 255.0, (double)b / 255.0, (double)a / 255.0);
        rt->pendingClear = YES;
        rt->pendingDepthClear = YES;
        return 1;
    }
    return fletch_mac_begin_frame(handle, r, g, b, a);
}

static int32_t tex_destroy_internal(uint64_t handle, uint32_t slot, uint32_t gen, int32_t allow_rt_owned) {
    if (handle == 0u || gen == 0u) {
        return 0;
    }
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if ((size_t)slot >= ctx->texLen) {
            return 0;
        }
        FletchTexSlot *s = &ctx->texSlots[slot];
        if (!s->alive || s->gen != gen || (!allow_rt_owned && s->rt_owned)) {
            return 0;
        }
        s->tex = nil;
        s->alive = 0u;
        s->rt_owned = 0u;
        s->gen = (s->gen == UINT32_MAX) ? 1u : (s->gen + 1u);
        if (ctx->texFreeLen >= ctx->texFreeCap) {
            size_t newCap = ctx->texFreeCap * 2u;
            uint32_t *next = realloc(ctx->texFree, newCap * sizeof(uint32_t));
            if (next != NULL) {
                ctx->texFree = next;
                ctx->texFreeCap = newCap;
            } else {
                return 1;
            }
        }
        ctx->texFree[ctx->texFreeLen] = slot;
        ctx->texFreeLen += 1u;
        return 1;
    }
}

int32_t fletch_mac_tex_destroy(uint64_t handle, uint32_t slot, uint32_t gen) {
    return tex_destroy_internal(handle, slot, gen, 0);
}

int32_t fletch_mac_tex_valid(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) {
        return 0;
    }
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    if ((size_t)slot >= ctx->texLen) {
        return 0;
    }
    FletchTexSlot *s = &ctx->texSlots[slot];
    return (s->alive && s->gen == gen) ? 1 : 0;
}

int32_t fletch_mac_begin_frame(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (handle == 0u) {
        return 0;
    }
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->frameOpen && !ctx->hasSubmitted && ctx->currentCmdBuf == nil) {
            uint32_t slot = ctx->ringIndex;
            ctx->vbufOff[slot] = 0u;
            ctx->ibufOff[slot] = 0u;
            ctx->stagedVStart = 0u;
            ctx->stagedIStart = 0u;
            ctx->stagedVertCount = 0u;
            ctx->stagedIndexCount = 0u;
            ctx->stagedCmdLen = 0u;
            ctx->cam2dActive = NO;
            ctx->clearColor = MTLClearColorMake(
                (double)r / 255.0,
                (double)g / 255.0,
                (double)b / 255.0,
                (double)a / 255.0
            );
            ctx->pendingClear = YES;
            ctx->pendingDepthClear = YES;
            return 1;
        }
        if (ctx->frameOpen && ctx->currentCmdBuf != nil) {
            [ctx->currentCmdBuf commit];
            [ctx->currentCmdBuf waitUntilCompleted];
            ctx->currentCmdBuf = nil;
            ctx->currentDrawable = nil;
        }
        if (!ctx->offscreen && !ctx->semAcquired && ctx->frameSem != nil) {
            dispatch_semaphore_wait(ctx->frameSem, DISPATCH_TIME_FOREVER);
            ctx->semAcquired = YES;
        }
        ctx->ringIndex = (ctx->ringIndex + 1u) % FLETCH_RING_SLOTS;
        uint32_t slot = ctx->ringIndex;
        ctx->vbufOff[slot] = 0u;
        ctx->ibufOff[slot] = 0u;
        ctx->vbuf3dOff[slot] = 0u;
        ctx->ibuf3dOff[slot] = 0u;
        ctx->instBufOff[slot] = 0u;
        ctx->stagedVStart = 0u;
        ctx->stagedIStart = 0u;
        ctx->stagedVertCount = 0u;
        ctx->stagedIndexCount = 0u;
        ctx->stagedCmdLen = 0u;
        ctx->cam2dActive = NO;
        ctx->clearColor = MTLClearColorMake(
            (double)r / 255.0,
            (double)g / 255.0,
            (double)b / 255.0,
            (double)a / 255.0
        );
        ctx->frameOpen = YES;
        ctx->pendingClear = YES;
        ctx->pendingDepthClear = YES;
        ctx->hasSubmitted = NO;
        return 1;
    }
}

static size_t align16(size_t n) {
    return (n + 15u) & ~((size_t)15u);
}

static BOOL grow_ring_buffer(
    id<MTLDevice> device,
    id<MTLBuffer> __strong *buf,
    uint8_t **ptr_out,
    size_t *cap,
    size_t copy_len,
    size_t required_total,
    FletchMacCtx *ctx
) {
    @autoreleasepool {
        // Wait for prior GPU work using this slot before reallocating a larger buffer.
        if (ctx->currentCmdBuf == nil && !ctx->offscreen && ctx->currentDrawable != nil) {
            ctx->currentCmdBuf = [ctx->queue commandBuffer];
        }
        if (ctx->currentCmdBuf != nil) {
            [ctx->currentCmdBuf commit];
            [ctx->currentCmdBuf waitUntilCompleted];
            ctx->currentCmdBuf = nil;
        }
        if (ctx->lastSubmittedCmdBuf != nil) {
            [ctx->lastSubmittedCmdBuf waitUntilCompleted];
            ctx->lastSubmittedCmdBuf = nil;
        }
        size_t nextCap = (*cap == 0u) ? 65536u : *cap;
        while (nextCap < required_total) {
            if (nextCap > SIZE_MAX / 2u) {
                nextCap = required_total;
                break;
            }
            nextCap *= 2u;
        }
        id<MTLBuffer> nb = [device newBufferWithLength:nextCap options:MTLResourceStorageModeShared];
        if (nb == nil) {
            return NO;
        }
        uint8_t *newPtr = (uint8_t *)nb.contents;
        if (*buf != nil && copy_len > 0u) {
            memcpy(newPtr, (*buf).contents, copy_len);
        }
        *buf = nb;
        if (ptr_out != NULL) {
            *ptr_out = newPtr;
        }
        *cap = nextCap;
        return YES;
    }
}

static BOOL ensure_ring_space(
    id<MTLDevice> device,
    id<MTLBuffer> __strong *buf,
    uint8_t **ptr_out,
    size_t *cap,
    size_t *off,
    size_t needed,
    size_t *out_offset,
    FletchMacCtx *ctx
) {
    size_t start = align16(*off);
    if (needed > SIZE_MAX - start) {
        return NO;
    }
    size_t total = start + needed;
    if (*buf != nil && total <= *cap) {
        *out_offset = start;
        *off = total;
        return YES;
    }
    if (!grow_ring_buffer(device, buf, ptr_out, cap, *off, total, ctx)) {
        return NO;
    }
    *out_offset = start;
    *off = total;
    return YES;
}

static inline FletchVertex2D apply_cam2d(const FletchMacCtx *ctx, FletchVertex2D v) {
    float dx = (v.px - ctx->cam2dTargetX) * ctx->cam2dZoom;
    float dy = (v.py - ctx->cam2dTargetY) * ctx->cam2dZoom;
    v.px = dx * ctx->cam2dCos - dy * ctx->cam2dSin + ctx->cam2dOffsetX;
    v.py = dx * ctx->cam2dSin + dy * ctx->cam2dCos + ctx->cam2dOffsetY;
    return v;
}

static inline BOOL append_staged_cmd(
    FletchMacCtx *ctx,
    uint32_t tex_slot,
    uint32_t tex_gen,
    uint32_t added_indices
) {
    if (added_indices == 0u) {
        return YES;
    }
    if (ctx->stagedCmdLen > 0u) {
        FletchDrawCmd *last = &ctx->stagedCmds[ctx->stagedCmdLen - 1u];
        if (last->tex_slot == tex_slot && last->tex_gen == tex_gen) {
            last->index_count += added_indices;
            return YES;
        }
    }
    if (ctx->stagedCmdLen >= ctx->stagedCmdCap) {
        size_t newCap = (ctx->stagedCmdCap == 0u) ? 256u : ctx->stagedCmdCap * 2u;
        FletchDrawCmd *next = realloc(ctx->stagedCmds, newCap * sizeof(FletchDrawCmd));
        if (next == NULL) {
            return NO;
        }
        ctx->stagedCmds = next;
        ctx->stagedCmdCap = newCap;
    }
    FletchDrawCmd cmd = {
        .first_index = ctx->stagedIndexCount - added_indices,
        .index_count = added_indices,
        .tex_slot = tex_slot,
        .tex_gen = tex_gen,
    };
    ctx->stagedCmds[ctx->stagedCmdLen] = cmd;
    ctx->stagedCmdLen += 1u;
    return YES;
}

static inline BOOL ensure_staged_2d_space(
    FletchMacCtx *ctx,
    uint32_t slot,
    size_t vbytes,
    size_t ibytes
) {
    if (ctx->stagedVertCount == 0u) {
        ctx->vbufOff[slot] = align16(ctx->vbufOff[slot]);
        ctx->ibufOff[slot] = align16(ctx->ibufOff[slot]);
        ctx->stagedVStart = ctx->vbufOff[slot];
        ctx->stagedIStart = ctx->ibufOff[slot];
    }
    size_t voff = ctx->vbufOff[slot];
    size_t ioff = ctx->ibufOff[slot];
    if (vbytes > SIZE_MAX - voff || ibytes > SIZE_MAX - ioff) {
        return NO;
    }
    if (__builtin_expect(ctx->vbufPtr[slot] == NULL || voff + vbytes > ctx->vbufCap[slot], 0)) {
        if (!grow_ring_buffer(ctx->device, &ctx->vbuf[slot], &ctx->vbufPtr[slot], &ctx->vbufCap[slot], voff, voff + vbytes, ctx)) {
            return NO;
        }
    }
    if (__builtin_expect(ctx->ibufPtr[slot] == NULL || ioff + ibytes > ctx->ibufCap[slot], 0)) {
        if (!grow_ring_buffer(ctx->device, &ctx->ibuf[slot], &ctx->ibufPtr[slot], &ctx->ibufCap[slot], ioff, ioff + ibytes, ctx)) {
            return NO;
        }
    }
    return YES;
}

void fletch_mac_set_camera_2d(
    uint64_t handle,
    float target_x,
    float target_y,
    float offset_x,
    float offset_y,
    float zoom,
    float rot_sin,
    float rot_cos
) {
    if (handle == 0u) return;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    ctx->cam2dActive = YES;
    ctx->cam2dTargetX = target_x;
    ctx->cam2dTargetY = target_y;
    ctx->cam2dOffsetX = offset_x;
    ctx->cam2dOffsetY = offset_y;
    ctx->cam2dZoom = zoom;
    ctx->cam2dSin = rot_sin;
    ctx->cam2dCos = rot_cos;
}

void fletch_mac_clear_camera_2d(uint64_t handle) {
    if (handle == 0u) return;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    ctx->cam2dActive = NO;
}

void fletch_mac_clear_2d(uint64_t handle) {
    if (handle == 0u) return;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    uint32_t slot = ctx->ringIndex;
    ctx->vbufOff[slot] = ctx->stagedVStart;
    ctx->ibufOff[slot] = ctx->stagedIStart;
    ctx->stagedVertCount = 0u;
    ctx->stagedIndexCount = 0u;
    ctx->stagedCmdLen = 0u;
    ctx->cam2dActive = NO;
}

int32_t fletch_mac_push_triangle_2d(
    uint64_t handle,
    const FletchVertex2D *v0,
    const FletchVertex2D *v1,
    const FletchVertex2D *v2,
    uint32_t tex_slot,
    uint32_t tex_gen
) {
    if (handle == 0u || v0 == NULL || v1 == NULL || v2 == NULL) {
        return 0;
    }
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    if (UINT32_MAX - ctx->stagedVertCount < 3u || UINT32_MAX - ctx->stagedIndexCount < 3u) {
        return 0;
    }
    uint32_t slot = ctx->ringIndex;
    const size_t vbytes = 3u * sizeof(FletchVertex2D);
    const size_t ibytes = 3u * sizeof(uint32_t);
    if (!ensure_staged_2d_space(ctx, slot, vbytes, ibytes)) {
        return 0;
    }
    FletchVertex2D *dstV = (FletchVertex2D *)(ctx->vbufPtr[slot] + ctx->vbufOff[slot]);
    uint32_t *dstI = (uint32_t *)(ctx->ibufPtr[slot] + ctx->ibufOff[slot]);
    if (ctx->cam2dActive) {
        dstV[0] = apply_cam2d(ctx, *v0);
        dstV[1] = apply_cam2d(ctx, *v1);
        dstV[2] = apply_cam2d(ctx, *v2);
    } else {
        dstV[0] = *v0;
        dstV[1] = *v1;
        dstV[2] = *v2;
    }
    uint32_t base = ctx->stagedVertCount;
    dstI[0] = base;
    dstI[1] = base + 1u;
    dstI[2] = base + 2u;
    ctx->vbufOff[slot] += vbytes;
    ctx->ibufOff[slot] += ibytes;
    ctx->stagedVertCount = base + 3u;
    ctx->stagedIndexCount += 3u;
    return append_staged_cmd(ctx, tex_slot, tex_gen, 3u) ? 1 : 0;
}

int32_t fletch_mac_push_quad_2d(
    uint64_t handle,
    const FletchVertex2D *v0,
    const FletchVertex2D *v1,
    const FletchVertex2D *v2,
    const FletchVertex2D *v3,
    uint32_t tex_slot,
    uint32_t tex_gen
) {
    if (handle == 0u || v0 == NULL || v1 == NULL || v2 == NULL || v3 == NULL) {
        return 0;
    }
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    if (UINT32_MAX - ctx->stagedVertCount < 4u || UINT32_MAX - ctx->stagedIndexCount < 6u) {
        return 0;
    }
    uint32_t slot = ctx->ringIndex;
    const size_t vbytes = 4u * sizeof(FletchVertex2D);
    const size_t ibytes = 6u * sizeof(uint32_t);
    if (!ensure_staged_2d_space(ctx, slot, vbytes, ibytes)) {
        return 0;
    }
    FletchVertex2D *dstV = (FletchVertex2D *)(ctx->vbufPtr[slot] + ctx->vbufOff[slot]);
    uint32_t *dstI = (uint32_t *)(ctx->ibufPtr[slot] + ctx->ibufOff[slot]);
    if (ctx->cam2dActive) {
        dstV[0] = apply_cam2d(ctx, *v0);
        dstV[1] = apply_cam2d(ctx, *v1);
        dstV[2] = apply_cam2d(ctx, *v2);
        dstV[3] = apply_cam2d(ctx, *v3);
    } else {
        dstV[0] = *v0;
        dstV[1] = *v1;
        dstV[2] = *v2;
        dstV[3] = *v3;
    }
    uint32_t base = ctx->stagedVertCount;
    dstI[0] = base;
    dstI[1] = base + 1u;
    dstI[2] = base + 2u;
    dstI[3] = base;
    dstI[4] = base + 2u;
    dstI[5] = base + 3u;
    ctx->vbufOff[slot] += vbytes;
    ctx->ibufOff[slot] += ibytes;
    ctx->stagedVertCount = base + 4u;
    ctx->stagedIndexCount += 6u;
    return append_staged_cmd(ctx, tex_slot, tex_gen, 6u) ? 1 : 0;
}

int32_t fletch_mac_push_mesh_2d(
    uint64_t handle,
    const FletchVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    uint32_t tex_slot,
    uint32_t tex_gen
) {
    if (handle == 0u) {
        return 0;
    }
    if (vert_count == 0u || index_count < 3u || (index_count % 3u) != 0u) {
        return 1;
    }
    if (verts == NULL || indices == NULL) {
        return 0;
    }
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    if (vert_count > (size_t)(UINT32_MAX - ctx->stagedVertCount) ||
        index_count > (size_t)(UINT32_MAX - ctx->stagedIndexCount)) {
        return 0;
    }
    for (size_t k = 0u; k < index_count; k++) {
        if ((size_t)indices[k] >= vert_count) {
            return 1;
        }
    }
    uint32_t slot = ctx->ringIndex;
    size_t vbytes = vert_count * sizeof(FletchVertex2D);
    size_t ibytes = index_count * sizeof(uint32_t);
    if (!ensure_staged_2d_space(ctx, slot, vbytes, ibytes)) {
        return 0;
    }
    FletchVertex2D *dstV = (FletchVertex2D *)(ctx->vbufPtr[slot] + ctx->vbufOff[slot]);
    uint32_t *dstI = (uint32_t *)(ctx->ibufPtr[slot] + ctx->ibufOff[slot]);
    if (ctx->cam2dActive) {
        for (size_t i = 0u; i < vert_count; i++) {
            dstV[i] = apply_cam2d(ctx, verts[i]);
        }
    } else {
        memcpy(dstV, verts, vbytes);
    }
    uint32_t base = ctx->stagedVertCount;
    for (size_t k = 0u; k < index_count; k++) {
        dstI[k] = base + indices[k];
    }
    ctx->vbufOff[slot] += vbytes;
    ctx->ibufOff[slot] += ibytes;
    ctx->stagedVertCount = base + (uint32_t)vert_count;
    ctx->stagedIndexCount += (uint32_t)index_count;
    return append_staged_cmd(ctx, tex_slot, tex_gen, (uint32_t)index_count) ? 1 : 0;
}

int32_t fletch_mac_flush_2d(uint64_t handle) {
    if (handle == 0u) {
        return 0;
    }
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    if (ctx->stagedIndexCount == 0u || ctx->stagedCmdLen == 0u) {
        return 1;
    }
    @autoreleasepool {
        id<MTLTexture> target = active_target_texture(ctx);
        id<MTLTexture> depth = ensure_depth_texture(ctx, target);
        if (target == nil || depth == nil) {
            return 0;
        }
        uint32_t slot = ctx->ringIndex;
        BOOL createdBuf = NO;
        if (ctx->currentCmdBuf == nil) {
            ctx->currentCmdBuf = [ctx->queue commandBuffer];
            createdBuf = (ctx->currentCmdBuf != nil);
        }
        if (ctx->currentCmdBuf == nil) return 0;
        MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
        rp.colorAttachments[0].texture = target;
        rp.colorAttachments[0].loadAction = active_pending_clear(ctx) ? MTLLoadActionClear : MTLLoadActionLoad;
        rp.colorAttachments[0].storeAction = MTLStoreActionStore;
        rp.colorAttachments[0].clearColor = active_clear_color(ctx);
        rp.depthAttachment.texture = depth;
        rp.depthAttachment.loadAction = active_pending_depth_clear(ctx) ? MTLLoadActionClear : MTLLoadActionLoad;
        rp.depthAttachment.storeAction = MTLStoreActionStore;
        rp.depthAttachment.clearDepth = 1.0;

        id<MTLRenderCommandEncoder> enc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:rp];
        if (enc == nil) {
            if (createdBuf) ctx->currentCmdBuf = nil;
            return 0;
        }
        uint32_t fi = active_format_index(ctx);
        uint32_t bi = ctx->blendMode & 3u;
        uint32_t msaa = active_msaa_samples(ctx);
        id<MTLRenderPipelineState> p2dMsaa = active_is_hdr(ctx) ? ctx->pipeline2dMsaaHdr[bi] : ctx->pipeline2dMsaa[bi];
        id<MTLRenderPipelineState> p2d = (msaa > 1u && p2dMsaa != nil) ? p2dMsaa : ctx->pipeline2d[fi][bi];
        [enc setRenderPipelineState:p2d];
        [enc setDepthStencilState:ctx->depthState2d];
        [enc setCullMode:MTLCullModeNone];
        if (apply_scissor_rect(ctx, enc, target, NO, 0, 0, 0, 0)) {
            [enc setVertexBuffer:ctx->vbuf[slot] offset:ctx->stagedVStart atIndex:0];
            FletchUniforms u = {
                .viewport_w = active_viewport_w(ctx),
                .viewport_h = active_viewport_h(ctx),
                .pad0 = 0.0f,
                .pad1 = 0.0f,
            };
            [enc setVertexBytes:&u length:sizeof(u) atIndex:1];

            for (size_t i = 0u; i < ctx->stagedCmdLen; i++) {
                FletchDrawCmd cmd = ctx->stagedCmds[i];
                if (cmd.index_count == 0u) {
                    continue;
                }
                if ((size_t)cmd.first_index > (size_t)ctx->stagedIndexCount ||
                    (size_t)cmd.index_count > (size_t)ctx->stagedIndexCount - (size_t)cmd.first_index) {
                    continue;
                }
                id<MTLSamplerState> smp = nil;
                id<MTLTexture> tex = lookup_texture_and_sampler(ctx, cmd.tex_slot, cmd.tex_gen, &smp);
                if (is_active_rt_tex_slot(ctx, cmd.tex_slot, cmd.tex_gen)) {
                    tex = ctx->whiteTex;
                    smp = ctx->samplers[0];
                }
                [enc setFragmentTexture:tex atIndex:0];
                [enc setFragmentSamplerState:smp atIndex:0];
                [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                                indexCount:cmd.index_count
                                 indexType:MTLIndexTypeUInt32
                               indexBuffer:ctx->ibuf[slot]
                         indexBufferOffset:ctx->stagedIStart + (size_t)cmd.first_index * sizeof(uint32_t)];
            }
        }
        [enc endEncoding];
        ctx->stagedVertCount = 0u;
        ctx->stagedIndexCount = 0u;
        ctx->stagedCmdLen = 0u;
        ctx->stagedVStart = ctx->vbufOff[slot];
        ctx->stagedIStart = ctx->ibufOff[slot];
        mark_active_cleared(ctx);
        return 1;
    }
}

int32_t fletch_mac_submit_batch(
    uint64_t handle,
    const FletchVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchDrawCmd *cmds,
    size_t cmd_count
) {
    if (handle == 0u) {
        return 0;
    }
    if (vert_count == 0u || index_count == 0u || cmd_count == 0u) {
        return 1;
    }
    if (verts == NULL || indices == NULL || cmds == NULL) {
        return 0;
    }
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        id<MTLTexture> target = active_target_texture(ctx);
        id<MTLTexture> depth = ensure_depth_texture(ctx, target);
        if (target == nil || depth == nil) {
            return 0;
        }
        uint32_t slot = ctx->ringIndex;
        if (vert_count > SIZE_MAX / sizeof(FletchVertex2D) || index_count > SIZE_MAX / sizeof(uint32_t)) {
            return 0;
        }
        size_t vbytes = vert_count * sizeof(FletchVertex2D);
        size_t ibytes = index_count * sizeof(uint32_t);
        size_t voff = 0u;
        size_t ioff = 0u;
        if (!ensure_ring_space(ctx->device, &ctx->vbuf[slot], &ctx->vbufPtr[slot], &ctx->vbufCap[slot], &ctx->vbufOff[slot], vbytes, &voff, ctx)) {
            return 0;
        }
        if (!ensure_ring_space(ctx->device, &ctx->ibuf[slot], &ctx->ibufPtr[slot], &ctx->ibufCap[slot], &ctx->ibufOff[slot], ibytes, &ioff, ctx)) {
            return 0;
        }
        memcpy((uint8_t *)ctx->vbuf[slot].contents + voff, verts, vbytes);
        memcpy((uint8_t *)ctx->ibuf[slot].contents + ioff, indices, ibytes);

        BOOL createdBuf = NO;
        if (ctx->currentCmdBuf == nil) {
            ctx->currentCmdBuf = [ctx->queue commandBuffer];
            createdBuf = (ctx->currentCmdBuf != nil);
        }
        if (ctx->currentCmdBuf == nil) return 0;
        MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
        rp.colorAttachments[0].texture = target;
        rp.colorAttachments[0].loadAction = active_pending_clear(ctx) ? MTLLoadActionClear : MTLLoadActionLoad;
        rp.colorAttachments[0].storeAction = MTLStoreActionStore;
        rp.colorAttachments[0].clearColor = active_clear_color(ctx);
        rp.depthAttachment.texture = depth;
        rp.depthAttachment.loadAction = active_pending_depth_clear(ctx) ? MTLLoadActionClear : MTLLoadActionLoad;
        rp.depthAttachment.storeAction = MTLStoreActionStore;
        rp.depthAttachment.clearDepth = 1.0;

        id<MTLRenderCommandEncoder> enc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:rp];
        if (enc == nil) {
            if (createdBuf) ctx->currentCmdBuf = nil;
            return 0;
        }
        uint32_t fi = active_format_index(ctx);
        uint32_t bi = ctx->blendMode & 3u;
        uint32_t msaa = active_msaa_samples(ctx);
        id<MTLRenderPipelineState> p2dMsaa = active_is_hdr(ctx) ? ctx->pipeline2dMsaaHdr[bi] : ctx->pipeline2dMsaa[bi];
        id<MTLRenderPipelineState> p2d = (msaa > 1u && p2dMsaa != nil) ? p2dMsaa : ctx->pipeline2d[fi][bi];
        [enc setRenderPipelineState:p2d];
        [enc setDepthStencilState:ctx->depthState2d];
        [enc setCullMode:MTLCullModeNone];
        if (apply_scissor_rect(ctx, enc, target, NO, 0, 0, 0, 0)) {
            [enc setVertexBuffer:ctx->vbuf[slot] offset:voff atIndex:0];
            FletchUniforms u = {
                .viewport_w = active_viewport_w(ctx),
                .viewport_h = active_viewport_h(ctx),
                .pad0 = 0.0f,
                .pad1 = 0.0f,
            };
            [enc setVertexBytes:&u length:sizeof(u) atIndex:1];

            for (size_t i = 0; i < cmd_count; i++) {
                FletchDrawCmd cmd = cmds[i];
                if (cmd.index_count == 0u) {
                    continue;
                }
                if ((size_t)cmd.first_index > index_count ||
                    (size_t)cmd.index_count > index_count - (size_t)cmd.first_index) {
                    continue;
                }
                id<MTLSamplerState> smp = nil;
                id<MTLTexture> tex = lookup_texture_and_sampler(ctx, cmd.tex_slot, cmd.tex_gen, &smp);
                if (is_active_rt_tex_slot(ctx, cmd.tex_slot, cmd.tex_gen)) {
                    tex = ctx->whiteTex;
                    smp = ctx->samplers[0];
                }
                [enc setFragmentTexture:tex atIndex:0];
                [enc setFragmentSamplerState:smp atIndex:0];
                [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                                indexCount:cmd.index_count
                                 indexType:MTLIndexTypeUInt32
                               indexBuffer:ctx->ibuf[slot]
                         indexBufferOffset:ioff + (size_t)cmd.first_index * sizeof(uint32_t)];
            }
        }
        [enc endEncoding];
        mark_active_cleared(ctx);
        return 1;
    }
}

int32_t fletch_mac_shadow_begin(
    uint64_t handle,
    uint32_t map_size,
    const FletchEnvShadowUniforms *env
) {
    if (handle == 0u || env == NULL || map_size < 32u || map_size > 2048u) return 0;
    if (!fletch_mac_flush_2d(handle)) {
        fletch_mac_clear_2d(handle);
        return 0;
    }
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->shadowTex == nil || ctx->shadowTex.width != map_size || ctx->shadowTex.height != map_size) {
            MTLTextureDescriptor *sd =
                [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
                                                                 width:map_size
                                                                height:map_size
                                                             mipmapped:NO];
            sd.storageMode = MTLStorageModePrivate;
            sd.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
            id<MTLTexture> nt = [ctx->device newTextureWithDescriptor:sd];
            if (nt == nil) {
                ctx->shadowActive = NO;
                ctx->shadowPendingClear = NO;
                ctx->env3d.shadow_params[0] = 0.0f;
                return 0;
            }
            ctx->shadowTex = nt;
            ctx->shadowSize = map_size;
        }
        ctx->env3d = *env;
        ctx->shadowCsm = NO;
        ctx->shadowCascade = 0u;
        ctx->shadowActive = YES;
        ctx->shadowPendingClear = YES;
        return 1;
    }
}

int32_t fletch_mac_begin_shadow_cascade_3d(
    uint64_t handle,
    uint32_t cascade,
    uint32_t map_size,
    const FletchEnvShadowUniforms *env
) {
    if (handle == 0u || env == NULL || map_size < 32u || map_size > 2048u) return 0;
    if (!fletch_mac_flush_2d(handle)) {
        fletch_mac_clear_2d(handle);
        return 0;
    }
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        uint32_t aw = map_size * 2u;
        if (ctx->shadowTex == nil || ctx->shadowTex.width != aw || ctx->shadowTex.height != map_size) {
            MTLTextureDescriptor *sd =
                [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
                                                                 width:aw
                                                                height:map_size
                                                             mipmapped:NO];
            sd.storageMode = MTLStorageModePrivate;
            sd.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
            id<MTLTexture> nt = [ctx->device newTextureWithDescriptor:sd];
            if (nt == nil) {
                ctx->shadowActive = NO;
                ctx->shadowCsm = NO;
                ctx->env3d.shadow_params[0] = 0.0f;
                return 0;
            }
            ctx->shadowTex = nt;
            ctx->shadowSize = map_size;
            ctx->shadowPendingClear = YES;
        } else if (cascade == 0u) {
            ctx->shadowPendingClear = YES;
        }
        if (cascade == 0u) {
            ctx->env3d = *env;
            ctx->shadowCascade = 0u;
        } else {
            ctx->shadowVp1 = *env;
            ctx->shadowCascade = 1u;
        }
        ctx->shadowCsm = YES;
        ctx->shadowActive = YES;
        return 1;
    }
}

void fletch_mac_set_ext_3d(uint64_t handle, const FletchExt3DUniforms *ext) {
    if (handle == 0u || ext == NULL) return;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    ctx->ext3d = *ext;
}

uint64_t fletch_mac_shader3d_create(uint64_t handle, const uint8_t *msl_src, size_t msl_len) {
    if (handle == 0u || msl_src == NULL || msl_len == 0u) return 0u;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        NSString *src = [[NSString alloc] initWithBytes:msl_src length:msl_len encoding:NSUTF8StringEncoding];
        if (src == nil) return 0u;
        MTLCompileOptions *opts = [[MTLCompileOptions alloc] init];
        if (@available(macOS 15.0, *)) {
            opts.mathMode = MTLMathModeSafe;
        } else {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
            opts.fastMathEnabled = NO;
#pragma clang diagnostic pop
        }
        NSError *err = nil;
        id<MTLLibrary> lib = [ctx->device newLibraryWithSource:src options:opts error:&err];
        if (lib == nil) return 0u;
        id<MTLFunction> vs = [lib newFunctionWithName:@"fletch_vs_c3d"];
        id<MTLFunction> vsi = [lib newFunctionWithName:@"fletch_vs_c3d_inst"];
        id<MTLFunction> vsSh = [lib newFunctionWithName:@"fletch_vs_c3d_shadow"];
        id<MTLFunction> vsShI = [lib newFunctionWithName:@"fletch_vs_c3d_shadow_inst"];
        id<MTLFunction> fs = [lib newFunctionWithName:@"fletch_fs_c3d"];
        if (vs == nil || vsi == nil || fs == nil) return 0u;
        id<MTLRenderPipelineState> psoSh = nil;
        id<MTLRenderPipelineState> psoShI = nil;
        if (vsSh != nil) {
            MTLRenderPipelineDescriptor *sd = [[MTLRenderPipelineDescriptor alloc] init];
            sd.vertexFunction = vsSh;
            sd.fragmentFunction = nil;
            sd.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
            psoSh = [ctx->device newRenderPipelineStateWithDescriptor:sd error:&err];
            if (vsShI != nil) {
                sd.vertexFunction = vsShI;
                psoShI = [ctx->device newRenderPipelineStateWithDescriptor:sd error:&err];
            }
        }
        MTLPixelFormat mainFmt = ctx->offscreen ? MTLPixelFormatRGBA8Unorm : MTLPixelFormatBGRA8Unorm;
        MTLPixelFormat fmts[3] = { mainFmt, MTLPixelFormatRGBA8Unorm, MTLPixelFormatRGBA16Float };
        id<MTLRenderPipelineState> psos[3][4];
        id<MTLRenderPipelineState> psoInsts[3][4];
        for (int f = 0; f < 3; f++) {
            for (uint32_t b = 0u; b < 4u; b++) {
                MTLRenderPipelineDescriptor *d = [[MTLRenderPipelineDescriptor alloc] init];
                d.vertexFunction = vs; d.fragmentFunction = fs;
                d.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
                d.colorAttachments[0].pixelFormat = fmts[f];
                configure_blend(d.colorAttachments[0], b);
                psos[f][b] = [ctx->device newRenderPipelineStateWithDescriptor:d error:&err];
                if (psos[f][b] == nil) return 0u;
                d.vertexFunction = vsi;
                psoInsts[f][b] = [ctx->device newRenderPipelineStateWithDescriptor:d error:&err];
                if (psoInsts[f][b] == nil) return 0u;
            }
        }
        id<MTLRenderPipelineState> pm[4] = { nil, nil, nil, nil };
        id<MTLRenderPipelineState> pim[4] = { nil, nil, nil, nil };
        id<MTLRenderPipelineState> pmh[4] = { nil, nil, nil, nil };
        id<MTLRenderPipelineState> pimh[4] = { nil, nil, nil, nil };
        if ([ctx->device supportsTextureSampleCount:4]) {
            for (uint32_t b = 0u; b < 4u; b++) {
                MTLRenderPipelineDescriptor *d = [[MTLRenderPipelineDescriptor alloc] init];
                d.vertexFunction = vs; d.fragmentFunction = fs; d.rasterSampleCount = 4u;
                d.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
                d.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
                configure_blend(d.colorAttachments[0], b);
                pm[b] = [ctx->device newRenderPipelineStateWithDescriptor:d error:&err];
                d.vertexFunction = vsi;
                pim[b] = [ctx->device newRenderPipelineStateWithDescriptor:d error:&err];
                d.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA16Float;
                d.vertexFunction = vs;
                pmh[b] = [ctx->device newRenderPipelineStateWithDescriptor:d error:&err];
                d.vertexFunction = vsi;
                pimh[b] = [ctx->device newRenderPipelineStateWithDescriptor:d error:&err];
            }
        }
        uint32_t slot = 0u, gen = 1u;
        if (ctx->shader3dFreeLen > 0u) {
            slot = ctx->shader3dFree[--ctx->shader3dFreeLen];
            gen = ctx->shader3dSlots[slot].gen;
        } else {
            if (ctx->shader3dLen >= ctx->shader3dCap) {
                size_t nc = ctx->shader3dCap == 0u ? 16u : ctx->shader3dCap * 2u;
                FletchShader3DSlot *next = calloc(nc, sizeof(FletchShader3DSlot));
                if (next == NULL) return 0u;
                for (size_t i = 0; i < ctx->shader3dLen; i++) {
                    next[i] = ctx->shader3dSlots[i];
                    for (int f = 0; f < 3; f++) for (int b = 0; b < 4; b++) {
                        ctx->shader3dSlots[i].pso[f][b] = nil;
                        ctx->shader3dSlots[i].psoInst[f][b] = nil;
                    }
                    for (int b = 0; b < 4; b++) {
                        ctx->shader3dSlots[i].psoMsaa[b] = nil;
                        ctx->shader3dSlots[i].psoInstMsaa[b] = nil;
                        ctx->shader3dSlots[i].psoMsaaHdr[b] = nil;
                        ctx->shader3dSlots[i].psoInstMsaaHdr[b] = nil;
                    }
                    ctx->shader3dSlots[i].psoShadow = nil;
                    ctx->shader3dSlots[i].psoShadowInst = nil;
                }
                free(ctx->shader3dSlots);
                ctx->shader3dSlots = next;
                ctx->shader3dCap = nc;
            }
            slot = (uint32_t)ctx->shader3dLen++;
            gen = 1u;
        }
        for (int f = 0; f < 3; f++) for (int b = 0; b < 4; b++) {
            ctx->shader3dSlots[slot].pso[f][b] = psos[f][b];
            ctx->shader3dSlots[slot].psoInst[f][b] = psoInsts[f][b];
        }
        for (int b = 0; b < 4; b++) {
            ctx->shader3dSlots[slot].psoMsaa[b] = pm[b];
            ctx->shader3dSlots[slot].psoInstMsaa[b] = pim[b];
            ctx->shader3dSlots[slot].psoMsaaHdr[b] = pmh[b];
            ctx->shader3dSlots[slot].psoInstMsaaHdr[b] = pimh[b];
        }
        ctx->shader3dSlots[slot].psoShadow = psoSh;
        ctx->shader3dSlots[slot].psoShadowInst = psoShI;
        ctx->shader3dSlots[slot].gen = gen;
        ctx->shader3dSlots[slot].alive = 1u;
        return ((uint64_t)gen << 32) | (uint64_t)slot;
    }
}

int32_t fletch_mac_shader3d_destroy(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if ((size_t)slot >= ctx->shader3dLen) return 0;
        FletchShader3DSlot *cs = &ctx->shader3dSlots[slot];
        if (!cs->alive || cs->gen != gen) return 0;
        sync_gpu_before_tex_mutate(ctx);
        for (int f = 0; f < 3; f++) for (int b = 0; b < 4; b++) { cs->pso[f][b] = nil; cs->psoInst[f][b] = nil; }
        for (int b = 0; b < 4; b++) { cs->psoMsaa[b] = nil; cs->psoInstMsaa[b] = nil; cs->psoMsaaHdr[b] = nil; cs->psoInstMsaaHdr[b] = nil; }
        cs->psoShadow = nil;
        cs->psoShadowInst = nil;
        cs->alive = 0u;
        cs->gen = (cs->gen == UINT32_MAX) ? 1u : (cs->gen + 1u);
        if (ctx->customShader3dActive && ctx->customShader3dSlot == slot && ctx->customShader3dGen == gen) {
            ctx->customShader3dActive = NO;
        }
        if (ctx->shader3dFreeLen >= ctx->shader3dFreeCap) {
            size_t nc = ctx->shader3dFreeCap == 0u ? 16u : ctx->shader3dFreeCap * 2u;
            uint32_t *next = realloc(ctx->shader3dFree, nc * sizeof(uint32_t));
            if (next != NULL) { ctx->shader3dFree = next; ctx->shader3dFreeCap = nc; } else { return 1; }
        }
        ctx->shader3dFree[ctx->shader3dFreeLen++] = slot;
        return 1;
    }
}

int32_t fletch_mac_set_custom_shader_3d(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t aux_tex_slot,
    uint32_t aux_tex_gen,
    const FletchShader3DScene *scene,
    const uint8_t *params_ptr,
    size_t params_len
) {
    if (handle == 0u || gen == 0u || scene == NULL) return 0;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    if ((size_t)slot >= ctx->shader3dLen) return 0;
    if (!ctx->shader3dSlots[slot].alive || ctx->shader3dSlots[slot].gen != gen) return 0;
    ctx->customShader3dActive = YES;
    ctx->customShader3dSlot = slot;
    ctx->customShader3dGen = gen;
    ctx->customAuxSlot[0] = aux_tex_slot;
    ctx->customAuxGen[0] = aux_tex_gen;
    ctx->customScene3d = *scene;
    memset(ctx->customParams3d, 0, sizeof(ctx->customParams3d));
    if (params_ptr != NULL && params_len > 0u) {
        size_t cp = params_len < sizeof(ctx->customParams3d) ? params_len : sizeof(ctx->customParams3d);
        memcpy(ctx->customParams3d, params_ptr, cp);
    }
    return 1;
}

void fletch_mac_set_custom_shader_3d_slot(uint64_t handle, uint32_t slot_idx, uint32_t tex_slot, uint32_t tex_gen) {
    if (handle == 0u) return;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    if (slot_idx < 8u) {
        ctx->customAuxSlot[slot_idx] = tex_slot;
        ctx->customAuxGen[slot_idx] = tex_gen;
    } else if (slot_idx == 8u) {
        ctx->customSceneDepthSlot = tex_slot;
        ctx->customSceneDepthGen = tex_gen;
    }
}

void fletch_mac_clear_custom_shader_3d(uint64_t handle) {
    if (handle == 0u) return;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    ctx->customShader3dActive = NO;
}

int32_t fletch_mac_shadow_end(uint64_t handle) {
    if (handle == 0u) return 0;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->shadowActive && ctx->shadowPendingClear && ctx->shadowTex != nil) {
            BOOL createdBuf = NO;
            if (ctx->currentCmdBuf == nil) {
                ctx->currentCmdBuf = [ctx->queue commandBuffer];
                createdBuf = (ctx->currentCmdBuf != nil);
            }
            if (ctx->currentCmdBuf == nil) {
                ctx->shadowActive = NO;
                ctx->shadowPendingClear = NO;
                ctx->env3d.shadow_params[0] = 0.0f;
                return 0;
            }
            MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
            rp.depthAttachment.texture = ctx->shadowTex;
            rp.depthAttachment.loadAction = MTLLoadActionClear;
            rp.depthAttachment.storeAction = MTLStoreActionStore;
            rp.depthAttachment.clearDepth = 1.0;
            id<MTLRenderCommandEncoder> enc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:rp];
            if (enc == nil) {
                if (createdBuf) ctx->currentCmdBuf = nil;
                ctx->shadowActive = NO;
                ctx->shadowPendingClear = NO;
                ctx->env3d.shadow_params[0] = 0.0f;
                return 0;
            }
            [enc endEncoding];
            ctx->shadowPendingClear = NO;
        }
        ctx->shadowActive = NO;
        return 1;
    }
}

void fletch_mac_shadow_clear(uint64_t handle) {
    if (handle == 0u) return;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    ctx->shadowActive = NO;
    ctx->shadowPendingClear = NO;
    ctx->shadowCsm = NO;
    ctx->shadowCascade = 0u;
    ctx->env3d.shadow_params[0] = 0.0f;
    ctx->ext3d.csm_params[0] = 0.0f;
}

void fletch_mac_set_env_3d(uint64_t handle, const FletchEnvShadowUniforms *env) {
    if (handle == 0u || env == NULL) return;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    ctx->env3d = *env;
}

int32_t fletch_mac_tex_is_valid(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    if ((size_t)slot >= ctx->texLen) return 0;
    FletchTexSlot *ts = &ctx->texSlots[slot];
    return (ts->alive && ts->gen == gen && ts->tex != nil) ? 1 : 0;
}

void fletch_mac_set_material_maps(
    uint64_t handle,
    uint32_t normal_slot,
    uint32_t normal_gen,
    uint32_t mr_slot,
    uint32_t mr_gen,
    uint32_t em_slot,
    uint32_t em_gen
) {
    if (handle == 0u) return;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    ctx->pbrNormalSlot = normal_slot;
    ctx->pbrNormalGen = normal_gen;
    ctx->pbrMrSlot = mr_slot;
    ctx->pbrMrGen = mr_gen;
    ctx->pbrEmSlot = em_slot;
    ctx->pbrEmGen = em_gen;
}

int32_t fletch_mac_draw_skybox_3d(
    uint64_t handle,
    const FletchSkyboxUniforms *sky_u,
    const FletchEnvShadowUniforms *env
) {
    if (handle == 0u || sky_u == NULL || env == NULL) return 0;
    if (!fletch_mac_flush_2d(handle)) {
        fletch_mac_clear_2d(handle);
        return 0;
    }
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        id<MTLTexture> target = active_target_texture(ctx);
        id<MTLTexture> depth = ensure_depth_texture(ctx, target);
        if (target == nil || depth == nil) return 0;
        BOOL createdBuf = NO;
        if (ctx->currentCmdBuf == nil) {
            ctx->currentCmdBuf = [ctx->queue commandBuffer];
            createdBuf = (ctx->currentCmdBuf != nil);
        }
        if (ctx->currentCmdBuf == nil) return 0;
        MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
        rp.colorAttachments[0].texture = target;
        rp.colorAttachments[0].loadAction = active_pending_clear(ctx) ? MTLLoadActionClear : MTLLoadActionLoad;
        rp.colorAttachments[0].storeAction = MTLStoreActionStore;
        rp.colorAttachments[0].clearColor = active_clear_color(ctx);
        rp.depthAttachment.texture = depth;
        rp.depthAttachment.loadAction = active_pending_depth_clear(ctx) ? MTLLoadActionClear : MTLLoadActionLoad;
        rp.depthAttachment.storeAction = MTLStoreActionStore;
        rp.depthAttachment.clearDepth = 1.0;

        id<MTLRenderCommandEncoder> enc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:rp];
        if (enc == nil) {
            if (createdBuf) ctx->currentCmdBuf = nil;
            return 0;
        }
        uint32_t fi = active_format_index(ctx);
        uint32_t msaa = active_msaa_samples(ctx);
        id<MTLRenderPipelineState> skyMsaa = active_is_hdr(ctx) ? ctx->pipelineSkyboxMsaaHdr : ctx->pipelineSkyboxMsaa;
        id<MTLRenderPipelineState> pso = (msaa > 1u && skyMsaa != nil) ? skyMsaa : ctx->pipelineSkybox[fi];
        [enc setRenderPipelineState:pso];
        [enc setDepthStencilState:ctx->depthStateSkybox];
        [enc setCullMode:MTLCullModeNone];
        if (apply_scissor_rect(ctx, enc, target, NO, 0, 0, 0, 0)) {
            FletchSkyboxUniforms skyCopy = *sky_u;
            skyCopy.cam_pos[3] = active_is_hdr(ctx) ? 2.0f : 1.0f;
            [enc setFragmentBytes:&skyCopy length:sizeof(FletchSkyboxUniforms) atIndex:0];
            [enc setFragmentBytes:env length:sizeof(FletchEnvShadowUniforms) atIndex:1];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
        }
        [enc endEncoding];
        mark_active_cleared(ctx);
        return 1;
    }
}

static int32_t submit_batch_3d_impl(
    uint64_t handle,
    const FletchVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchDrawCmd *cmds,
    size_t cmd_count,
    const FletchInstance3D *instances,
    size_t instance_count,
    const FletchUniforms3D *uniforms,
    id<MTLBuffer> staticVbuf,
    id<MTLBuffer> staticIbuf
) {
    if (handle == 0u) return 0;
    if (!fletch_mac_flush_2d(handle)) {
        fletch_mac_clear_2d(handle);
        return 0;
    }
    if (vert_count == 0u || index_count == 0u || cmd_count == 0u) return 1;
    if (instances != NULL && instance_count == 0u) return 1;
    int useStatic = (staticVbuf != nil && staticIbuf != nil);
    if ((!useStatic && (verts == NULL || indices == NULL)) || cmds == NULL || uniforms == NULL) return 0;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        uint32_t slot = ctx->ringIndex;
        if ((!useStatic && (vert_count > SIZE_MAX / sizeof(FletchVertex3D) || index_count > SIZE_MAX / sizeof(uint32_t))) ||
            (instances != NULL && instance_count > SIZE_MAX / sizeof(FletchInstance3D))) {
            return 0;
        }
        id<MTLBuffer> vbuf = staticVbuf;
        id<MTLBuffer> ibuf = staticIbuf;
        size_t voff = 0u;
        size_t ioff = 0u;
        if (!useStatic) {
            size_t vbytes = vert_count * sizeof(FletchVertex3D);
            size_t ibytes = index_count * sizeof(uint32_t);
            if (!ensure_ring_space(ctx->device, &ctx->vbuf3d[slot], NULL, &ctx->vbuf3dCap[slot], &ctx->vbuf3dOff[slot], vbytes, &voff, ctx)) return 0;
            if (!ensure_ring_space(ctx->device, &ctx->ibuf3d[slot], NULL, &ctx->ibuf3dCap[slot], &ctx->ibuf3dOff[slot], ibytes, &ioff, ctx)) return 0;
            memcpy((uint8_t *)ctx->vbuf3d[slot].contents + voff, verts, vbytes);
            memcpy((uint8_t *)ctx->ibuf3d[slot].contents + ioff, indices, ibytes);
            vbuf = ctx->vbuf3d[slot];
            ibuf = ctx->ibuf3d[slot];
        }

        id<MTLBuffer> instBuf = nil;
        size_t instOff = 0u;
        if (instances != NULL) {
            size_t instBytes = instance_count * sizeof(FletchInstance3D);
            if (!ensure_ring_space(ctx->device, &ctx->instBuf[slot], NULL, &ctx->instBufCap[slot], &ctx->instBufOff[slot], instBytes, &instOff, ctx)) return 0;
            memcpy((uint8_t *)ctx->instBuf[slot].contents + instOff, instances, instBytes);
            instBuf = ctx->instBuf[slot];
        }

        if (ctx->shadowActive && ctx->shadowTex != nil) {
            BOOL createdBuf = NO;
            if (ctx->currentCmdBuf == nil) {
                ctx->currentCmdBuf = [ctx->queue commandBuffer];
                createdBuf = (ctx->currentCmdBuf != nil);
            }
            if (ctx->currentCmdBuf == nil) return 0;
            MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
            rp.depthAttachment.texture = ctx->shadowTex;
            rp.depthAttachment.loadAction = ctx->shadowPendingClear ? MTLLoadActionClear : MTLLoadActionLoad;
            rp.depthAttachment.storeAction = MTLStoreActionStore;
            rp.depthAttachment.clearDepth = 1.0;
            id<MTLRenderCommandEncoder> enc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:rp];
            if (enc == nil) {
                if (createdBuf) ctx->currentCmdBuf = nil;
                return 0;
            }
            BOOL useC3dSh = (ctx->customShader3dActive && (size_t)ctx->customShader3dSlot < ctx->shader3dLen &&
                ctx->shader3dSlots[ctx->customShader3dSlot].alive &&
                ctx->shader3dSlots[ctx->customShader3dSlot].gen == ctx->customShader3dGen &&
                ctx->shader3dSlots[ctx->customShader3dSlot].psoShadow != nil);
            const FletchEnvShadowUniforms *senv = (ctx->shadowCsm && ctx->shadowCascade) ? &ctx->shadowVp1 : &ctx->env3d;
            if (useC3dSh) {
                FletchShader3DSlot *cs = &ctx->shader3dSlots[ctx->customShader3dSlot];
                id<MTLRenderPipelineState> shPso = (instances != NULL && cs->psoShadowInst != nil) ? cs->psoShadowInst : cs->psoShadow;
                [enc setRenderPipelineState:shPso];
                [enc setDepthStencilState:ctx->depthState3d];
                [enc setCullMode:MTLCullModeNone];
                if (ctx->shadowCsm) {
                    MTLViewport cvp = { (double)(ctx->shadowCascade ? ctx->shadowSize : 0u), 0.0, (double)ctx->shadowSize, (double)ctx->shadowSize, 0.0, 1.0 };
                    [enc setViewport:cvp];
                }
                FletchShader3DScene scSh = ctx->customScene3d;
                memcpy(scSh.vp, senv->light_vp, sizeof(scSh.vp));
                [enc setVertexBuffer:vbuf offset:voff atIndex:0];
                [enc setVertexBytes:&scSh length:sizeof(FletchShader3DScene) atIndex:1];
                if (instBuf != nil) {
                    [enc setVertexBuffer:instBuf offset:instOff atIndex:2];
                }
                [enc setVertexBytes:ctx->customParams3d length:1024 atIndex:3];
                for (uint32_t ai = 0u; ai < 8u; ai++) {
                    id<MTLSamplerState> as = ctx->samplers[0];
                    id<MTLTexture> at = lookup_texture_and_sampler(ctx, ctx->customAuxSlot[ai], ctx->customAuxGen[ai], &as);
                    if (is_active_rt_tex_slot(ctx, ctx->customAuxSlot[ai], ctx->customAuxGen[ai]) || at == ctx->shadowTex) {
                        at = ctx->whiteTex; as = ctx->samplers[0];
                    }
                    [enc setVertexTexture:at atIndex:ai];
                    [enc setVertexSamplerState:as atIndex:ai];
                }
            } else {
                [enc setRenderPipelineState:(instances != NULL ? ctx->pipelineShadowInst : ctx->pipelineShadow)];
                [enc setDepthStencilState:ctx->depthState3d];
                [enc setCullMode:MTLCullModeNone];
                if (ctx->shadowCsm) {
                    MTLViewport cvp = { (double)(ctx->shadowCascade ? ctx->shadowSize : 0u), 0.0, (double)ctx->shadowSize, (double)ctx->shadowSize, 0.0, 1.0 };
                    [enc setViewport:cvp];
                }
                [enc setVertexBuffer:vbuf offset:voff atIndex:0];
                [enc setVertexBytes:senv length:sizeof(FletchEnvShadowUniforms) atIndex:1];
                if (instBuf != nil) {
                    [enc setVertexBuffer:instBuf offset:instOff atIndex:2];
                }
            }
            for (size_t i = 0; i < cmd_count; i++) {
                FletchDrawCmd cmd = cmds[i];
                if (cmd.index_count == 0u || (size_t)cmd.first_index > index_count ||
                    (size_t)cmd.index_count > index_count - (size_t)cmd.first_index) continue;
                [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                                indexCount:cmd.index_count
                                 indexType:MTLIndexTypeUInt32
                               indexBuffer:ibuf
                         indexBufferOffset:ioff + (size_t)cmd.first_index * sizeof(uint32_t)
                             instanceCount:(instances != NULL ? instance_count : 1u)];
            }
            [enc endEncoding];
            ctx->shadowPendingClear = NO;
            return 1;
        }

        id<MTLTexture> target = active_target_texture(ctx);
        id<MTLTexture> depth = ensure_depth_texture(ctx, target);
        if (target == nil || depth == nil) return 0;
        BOOL createdBuf = NO;
        if (ctx->currentCmdBuf == nil) {
            ctx->currentCmdBuf = [ctx->queue commandBuffer];
            createdBuf = (ctx->currentCmdBuf != nil);
        }
        if (ctx->currentCmdBuf == nil) return 0;
        MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
        rp.colorAttachments[0].texture = target;
        rp.colorAttachments[0].loadAction = active_pending_clear(ctx) ? MTLLoadActionClear : MTLLoadActionLoad;
        rp.colorAttachments[0].storeAction = MTLStoreActionStore;
        rp.colorAttachments[0].clearColor = active_clear_color(ctx);
        rp.depthAttachment.texture = depth;
        rp.depthAttachment.loadAction = active_pending_depth_clear(ctx) ? MTLLoadActionClear : MTLLoadActionLoad;
        rp.depthAttachment.storeAction = MTLStoreActionStore;
        rp.depthAttachment.clearDepth = 1.0;

        id<MTLRenderCommandEncoder> enc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:rp];
        if (enc == nil) {
            if (createdBuf) ctx->currentCmdBuf = nil;
            return 0;
        }
        uint32_t fi = active_format_index(ctx);
        uint32_t bi = ctx->blendMode & 3u;
        uint32_t msaa = active_msaa_samples(ctx);
        BOOL useHdr = active_is_hdr(ctx);
        if (ctx->customShader3dActive && (size_t)ctx->customShader3dSlot < ctx->shader3dLen &&
            ctx->shader3dSlots[ctx->customShader3dSlot].alive &&
            ctx->shader3dSlots[ctx->customShader3dSlot].gen == ctx->customShader3dGen) {
            FletchShader3DSlot *cs = &ctx->shader3dSlots[ctx->customShader3dSlot];
            id<MTLRenderPipelineState> cpso = nil;
            if (instances != NULL) {
                id<MTLRenderPipelineState> pm = useHdr ? cs->psoInstMsaaHdr[bi] : cs->psoInstMsaa[bi];
                cpso = (msaa > 1u && pm != nil) ? pm : cs->psoInst[fi][bi];
            } else {
                id<MTLRenderPipelineState> pm = useHdr ? cs->psoMsaaHdr[bi] : cs->psoMsaa[bi];
                cpso = (msaa > 1u && pm != nil) ? pm : cs->pso[fi][bi];
            }
            [enc setRenderPipelineState:cpso];
            [enc setDepthStencilState:ctx->depthStates3d[ctx->depthTest3d <= 2u ? ctx->depthTest3d : 0u][ctx->depthWrite3d ? 1u : 0u]];
            [enc setFrontFacingWinding:MTLWindingCounterClockwise];
            [enc setCullMode:(ctx->cullMode3d == 1u ? MTLCullModeBack : (ctx->cullMode3d == 2u ? MTLCullModeFront : MTLCullModeNone))];
            if (apply_scissor_rect(ctx, enc, target, NO, 0, 0, 0, 0)) {
                FletchShader3DScene sc = ctx->customScene3d;
                sc.env_params[0] = useHdr ? 65504.0f : 1.0f;
                [enc setVertexBuffer:vbuf offset:voff atIndex:0];
                [enc setVertexBytes:&sc length:sizeof(FletchShader3DScene) atIndex:1];
                if (instBuf != nil) [enc setVertexBuffer:instBuf offset:instOff atIndex:2];
                [enc setVertexBytes:ctx->customParams3d length:1024 atIndex:3];
                [enc setFragmentBytes:&sc length:sizeof(FletchShader3DScene) atIndex:0];
                [enc setFragmentBytes:ctx->customParams3d length:1024 atIndex:1];
                [enc setFragmentBytes:&ctx->env3d length:sizeof(FletchEnvShadowUniforms) atIndex:2];
                FletchExt3DUniforms extCopy = ctx->ext3d;
                extCopy.extra_meta[2] = (float)target.width;
                extCopy.extra_meta[3] = (float)target.height;
                [enc setFragmentBytes:&extCopy length:sizeof(FletchExt3DUniforms) atIndex:3];
                id<MTLTexture> shTex = (!ctx->shadowActive && ctx->env3d.shadow_params[0] > 0.5f && ctx->shadowTex != nil) ? ctx->shadowTex : ctx->dummyShadowTex;
                [enc setFragmentTexture:shTex atIndex:1];
                for (uint32_t ai = 0u; ai < 8u; ai++) {
                    id<MTLSamplerState> auxSmp = ctx->samplers[0];
                    id<MTLTexture> auxTex = lookup_texture_and_sampler(ctx, ctx->customAuxSlot[ai], ctx->customAuxGen[ai], &auxSmp);
                    if (is_active_rt_tex_slot(ctx, ctx->customAuxSlot[ai], ctx->customAuxGen[ai])) { auxTex = ctx->whiteTex; auxSmp = ctx->samplers[0]; }
                    [enc setVertexTexture:auxTex atIndex:ai];
                    [enc setVertexSamplerState:auxSmp atIndex:ai];
                    [enc setFragmentTexture:auxTex atIndex:(2u + ai)];
                    [enc setFragmentSamplerState:auxSmp atIndex:(1u + ai)];
                }
                id<MTLTexture> sdepthTex = ctx->dummyShadowTex;
                if (ctx->customSceneDepthGen != 0u && (size_t)ctx->customSceneDepthSlot < ctx->texLen &&
                    !is_active_rt_tex_slot(ctx, ctx->customSceneDepthSlot, ctx->customSceneDepthGen)) {
                    FletchTexSlot *ds = &ctx->texSlots[ctx->customSceneDepthSlot];
                    if (ds->alive && ds->gen == ctx->customSceneDepthGen && ds->tex != nil && ds->tex.pixelFormat == MTLPixelFormatDepth32Float) {
                        sdepthTex = ds->tex;
                    }
                }
                [enc setFragmentTexture:sdepthTex atIndex:10];
                for (size_t i = 0; i < cmd_count; i++) {
                    FletchDrawCmd cmd = cmds[i];
                    if (cmd.index_count == 0u || (size_t)cmd.first_index > index_count ||
                        (size_t)cmd.index_count > index_count - (size_t)cmd.first_index) continue;
                    id<MTLSamplerState> smp = nil;
                    id<MTLTexture> tex = lookup_texture_and_sampler(ctx, cmd.tex_slot, cmd.tex_gen, &smp);
                    if (is_active_rt_tex_slot(ctx, cmd.tex_slot, cmd.tex_gen)) { tex = ctx->whiteTex; smp = ctx->samplers[0]; }
                    [enc setFragmentTexture:tex atIndex:0];
                    [enc setFragmentSamplerState:smp atIndex:0];
                    [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                                    indexCount:cmd.index_count
                                     indexType:MTLIndexTypeUInt32
                                   indexBuffer:ibuf
                             indexBufferOffset:ioff + (size_t)cmd.first_index * sizeof(uint32_t)
                                 instanceCount:(instances != NULL ? instance_count : 1u)];
                }
            }
            [enc endEncoding];
            mark_active_cleared(ctx);
            return 1;
        }
        id<MTLRenderPipelineState> pso = nil;
        if (instances != NULL) {
            id<MTLRenderPipelineState> pm = useHdr ? ctx->pipeline3dInstMsaaHdr[bi] : ctx->pipeline3dInstMsaa[bi];
            pso = (msaa > 1u && pm != nil) ? pm : ctx->pipeline3dInst[fi][bi];
        } else {
            id<MTLRenderPipelineState> pm = useHdr ? ctx->pipeline3dMsaaHdr[bi] : ctx->pipeline3dMsaa[bi];
            pso = (msaa > 1u && pm != nil) ? pm : ctx->pipeline3d[fi][bi];
        }
        [enc setRenderPipelineState:pso];
        [enc setDepthStencilState:ctx->depthStates3d[ctx->depthTest3d <= 2u ? ctx->depthTest3d : 0u][ctx->depthWrite3d ? 1u : 0u]];
        [enc setFrontFacingWinding:MTLWindingCounterClockwise];
        [enc setCullMode:(ctx->cullMode3d == 1u ? MTLCullModeBack : (ctx->cullMode3d == 2u ? MTLCullModeFront : MTLCullModeNone))];
        if (apply_scissor_rect(ctx, enc, target, NO, 0, 0, 0, 0)) {
            FletchUniforms3D uCopy = *uniforms;
            uCopy.l3_cone[3] = useHdr ? 1.0f : 0.0f;
            [enc setVertexBuffer:vbuf offset:voff atIndex:0];
            [enc setVertexBytes:&uCopy length:sizeof(FletchUniforms3D) atIndex:1];
            if (instBuf != nil) {
                [enc setVertexBuffer:instBuf offset:instOff atIndex:2];
            }
            [enc setVertexBytes:&ctx->env3d length:sizeof(FletchEnvShadowUniforms) atIndex:3];
            [enc setVertexBytes:&ctx->ext3d length:sizeof(FletchExt3DUniforms) atIndex:4];
            id<MTLTexture> shTex = (!ctx->shadowActive && ctx->env3d.shadow_params[0] > 0.5f && ctx->shadowTex != nil) ? ctx->shadowTex : ctx->dummyShadowTex;
            int pbrFlags = (int)(uniforms->camera_pos[3] + 0.5f);
            id<MTLTexture> nmTex = ctx->whiteTex;
            id<MTLTexture> mrTex = ctx->whiteTex;
            id<MTLTexture> emTex = ctx->whiteTex;
            id<MTLSamplerState> nmSmp = ctx->samplers[0];
            id<MTLSamplerState> mrSmp = ctx->samplers[0];
            id<MTLSamplerState> emSmp = ctx->samplers[0];
            if (pbrFlags != 0) {
                if ((pbrFlags & 1) != 0 && !is_active_rt_tex_slot(ctx, ctx->pbrNormalSlot, ctx->pbrNormalGen)) {
                    nmTex = lookup_texture_and_sampler(ctx, ctx->pbrNormalSlot, ctx->pbrNormalGen, &nmSmp);
                }
                if ((pbrFlags & 2) != 0 && !is_active_rt_tex_slot(ctx, ctx->pbrMrSlot, ctx->pbrMrGen)) {
                    mrTex = lookup_texture_and_sampler(ctx, ctx->pbrMrSlot, ctx->pbrMrGen, &mrSmp);
                }
                if ((pbrFlags & 4) != 0 && !is_active_rt_tex_slot(ctx, ctx->pbrEmSlot, ctx->pbrEmGen)) {
                    emTex = lookup_texture_and_sampler(ctx, ctx->pbrEmSlot, ctx->pbrEmGen, &emSmp);
                }
            }
            [enc setFragmentTexture:shTex atIndex:1];
            [enc setFragmentTexture:nmTex atIndex:2];
            [enc setFragmentTexture:mrTex atIndex:3];
            [enc setFragmentTexture:emTex atIndex:4];
            [enc setFragmentSamplerState:nmSmp atIndex:1];
            [enc setFragmentSamplerState:mrSmp atIndex:2];
            [enc setFragmentSamplerState:emSmp atIndex:3];
            [enc setFragmentBytes:&ctx->env3d length:sizeof(FletchEnvShadowUniforms) atIndex:0];
            [enc setFragmentBytes:&uCopy length:sizeof(FletchUniforms3D) atIndex:1];
            [enc setFragmentBytes:&ctx->ext3d length:sizeof(FletchExt3DUniforms) atIndex:2];
            for (size_t i = 0; i < cmd_count; i++) {
                FletchDrawCmd cmd = cmds[i];
                if (cmd.index_count == 0u || (size_t)cmd.first_index > index_count ||
                    (size_t)cmd.index_count > index_count - (size_t)cmd.first_index) continue;
                id<MTLSamplerState> smp = nil;
                id<MTLTexture> tex = lookup_texture_and_sampler(ctx, cmd.tex_slot, cmd.tex_gen, &smp);
                if (is_active_rt_tex_slot(ctx, cmd.tex_slot, cmd.tex_gen)) {
                    tex = ctx->whiteTex;
                    smp = ctx->samplers[0];
                }
                [enc setFragmentTexture:tex atIndex:0];
                [enc setFragmentSamplerState:smp atIndex:0];
                [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                                indexCount:cmd.index_count
                                 indexType:MTLIndexTypeUInt32
                               indexBuffer:ibuf
                         indexBufferOffset:ioff + (size_t)cmd.first_index * sizeof(uint32_t)
                             instanceCount:(instances != NULL ? instance_count : 1u)];
            }
        }
        [enc endEncoding];
        mark_active_cleared(ctx);
        return 1;
    }
}

int32_t fletch_mac_submit_batch_3d(
    uint64_t handle,
    const FletchVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchDrawCmd *cmds,
    size_t cmd_count,
    const FletchUniforms3D *uniforms
) {
    return submit_batch_3d_impl(handle, verts, vert_count, indices, index_count, cmds, cmd_count, NULL, 0u, uniforms, nil, nil);
}

int32_t fletch_mac_submit_batch_3d_inst(
    uint64_t handle,
    const FletchVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchDrawCmd *cmds,
    size_t cmd_count,
    const FletchInstance3D *instances,
    size_t instance_count,
    const FletchUniforms3D *uniforms
) {
    if (handle == 0u) return 0;
    if (instance_count == 0u) return 1;
    if (instances == NULL) return 0;
    return submit_batch_3d_impl(handle, verts, vert_count, indices, index_count, cmds, cmd_count, instances, instance_count, uniforms, nil, nil);
}

uint64_t fletch_mac_mesh_create(
    uint64_t handle,
    const FletchVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
) {
    if (handle == 0u || verts == NULL || indices == NULL) return 0u;
    if (vert_count == 0u || vert_count > UINT32_MAX || index_count < 3u || index_count > UINT32_MAX || (index_count % 3u) != 0u) return 0u;
    if (vert_count > SIZE_MAX / sizeof(FletchVertex3D) || index_count > SIZE_MAX / sizeof(uint32_t)) return 0u;
    for (size_t i = 0u; i < index_count; i++) {
        if ((size_t)indices[i] >= vert_count) return 0u;
    }
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->device == nil) return 0u;
        id<MTLBuffer> vb = [ctx->device newBufferWithBytes:verts
                                                    length:vert_count * sizeof(FletchVertex3D)
                                                   options:MTLResourceStorageModeShared];
        if (vb == nil) return 0u;
        id<MTLBuffer> ib = [ctx->device newBufferWithBytes:indices
                                                    length:index_count * sizeof(uint32_t)
                                                   options:MTLResourceStorageModeShared];
        if (ib == nil) return 0u;
        uint32_t slot = 0u;
        if (ctx->meshFreeLen > 0u) {
            slot = ctx->meshFree[--ctx->meshFreeLen];
        } else {
            if (ctx->meshLen == ctx->meshCap) {
                size_t nc = ctx->meshCap == 0u ? 16u : ctx->meshCap * 2u;
                FletchMeshSlot *next = calloc(nc, sizeof(FletchMeshSlot));
                if (next == NULL) return 0u;
                for (size_t i = 0u; i < ctx->meshLen; i++) {
                    next[i].vbuf = ctx->meshSlots[i].vbuf;
                    next[i].ibuf = ctx->meshSlots[i].ibuf;
                    next[i].vertCount = ctx->meshSlots[i].vertCount;
                    next[i].indexCount = ctx->meshSlots[i].indexCount;
                    next[i].gen = ctx->meshSlots[i].gen;
                    next[i].alive = ctx->meshSlots[i].alive;
                    ctx->meshSlots[i].vbuf = nil;
                    ctx->meshSlots[i].ibuf = nil;
                }
                free(ctx->meshSlots);
                ctx->meshSlots = next;
                ctx->meshCap = nc;
            }
            if (ctx->meshLen >= UINT32_MAX) return 0u;
            slot = (uint32_t)ctx->meshLen++;
            ctx->meshSlots[slot].gen = 1u;
        }
        FletchMeshSlot *s = &ctx->meshSlots[slot];
        if (s->gen == 0u) s->gen = 1u;
        s->vbuf = vb;
        s->ibuf = ib;
        s->vertCount = (uint32_t)vert_count;
        s->indexCount = (uint32_t)index_count;
        s->alive = 1u;
        return (uint64_t)slot | ((uint64_t)s->gen << 32u);
    }
}

int32_t fletch_mac_mesh_update(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const FletchVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
) {
    if (handle == 0u || gen == 0u || verts == NULL || indices == NULL) return 0;
    if (vert_count == 0u || vert_count > UINT32_MAX || index_count < 3u || index_count > UINT32_MAX || (index_count % 3u) != 0u) return 0;
    if (vert_count > SIZE_MAX / sizeof(FletchVertex3D) || index_count > SIZE_MAX / sizeof(uint32_t)) return 0;
    for (size_t i = 0u; i < index_count; i++) {
        if ((size_t)indices[i] >= vert_count) return 0;
    }
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->device == nil || (size_t)slot >= ctx->meshLen) return 0;
        FletchMeshSlot *s = &ctx->meshSlots[slot];
        if (!s->alive || s->gen != gen) return 0;
        sync_gpu_before_tex_mutate(ctx);
        size_t vb_bytes = vert_count * sizeof(FletchVertex3D);
        size_t ib_bytes = index_count * sizeof(uint32_t);
        id<MTLBuffer> newVb = nil;
        id<MTLBuffer> newIb = nil;
        int needVb = !(s->vbuf != nil && s->vbuf.length >= vb_bytes);
        int needIb = !(s->ibuf != nil && s->ibuf.length >= ib_bytes);
        if (needVb) {
            newVb = [ctx->device newBufferWithBytes:verts length:vb_bytes options:MTLResourceStorageModeShared];
            if (newVb == nil) return 0;
        }
        if (needIb) {
            newIb = [ctx->device newBufferWithBytes:indices length:ib_bytes options:MTLResourceStorageModeShared];
            if (newIb == nil) return 0;
        }
        if (needVb) {
            s->vbuf = newVb;
        } else {
            memcpy(s->vbuf.contents, verts, vb_bytes);
        }
        if (needIb) {
            s->ibuf = newIb;
        } else {
            memcpy(s->ibuf.contents, indices, ib_bytes);
        }
        s->vertCount = (uint32_t)vert_count;
        s->indexCount = (uint32_t)index_count;
        return 1;
    }
}

int32_t fletch_mac_mesh_destroy(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if ((size_t)slot >= ctx->meshLen) return 0;
        FletchMeshSlot *s = &ctx->meshSlots[slot];
        if (!s->alive || s->gen != gen) return 0;
        s->vbuf = nil;
        s->ibuf = nil;
        s->vertCount = 0u;
        s->indexCount = 0u;
        s->alive = 0u;
        s->gen = (s->gen == 0xFFFFFFFFu) ? 1u : (s->gen + 1u);
        if (ctx->meshFreeLen == ctx->meshFreeCap) {
            size_t nc = ctx->meshFreeCap == 0u ? 16u : ctx->meshFreeCap * 2u;
            uint32_t *nf = realloc(ctx->meshFree, nc * sizeof(uint32_t));
            if (nf == NULL) return 1;
            ctx->meshFree = nf;
            ctx->meshFreeCap = nc;
        }
        ctx->meshFree[ctx->meshFreeLen++] = slot;
        return 1;
    }
}

int32_t fletch_mac_mesh_valid(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
    if ((size_t)slot >= ctx->meshLen) return 0;
    FletchMeshSlot *s = &ctx->meshSlots[slot];
    return (s->alive && s->gen == gen && s->vbuf != nil && s->ibuf != nil) ? 1 : 0;
}

int32_t fletch_mac_submit_mesh_3d(
    uint64_t handle,
    uint32_t mesh_slot,
    uint32_t mesh_gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    const FletchInstance3D *instances,
    size_t instance_count,
    const FletchUniforms3D *uniforms
) {
    if (handle == 0u || uniforms == NULL) return 0;
    if (instance_count == 0u) return 1;
    if (instances == NULL) return 0;
    id<MTLBuffer> vbuf = nil;
    id<MTLBuffer> ibuf = nil;
    uint32_t vcount = 0u;
    uint32_t icount = 0u;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (!ctx) return 0;
        if (mesh_gen == 0u || (size_t)mesh_slot >= ctx->meshLen) return 1;
        FletchMeshSlot *s = &ctx->meshSlots[mesh_slot];
        if (!s->alive || s->gen != mesh_gen || s->vbuf == nil || s->ibuf == nil) return 1;
        vbuf = s->vbuf;
        ibuf = s->ibuf;
        vcount = s->vertCount;
        icount = s->indexCount;
    }
    FletchDrawCmd cmd = { 0u, icount, tex_slot, tex_gen };
    return submit_batch_3d_impl(handle, NULL, vcount, NULL, icount, &cmd, 1u, instances, instance_count, uniforms, vbuf, ibuf);
}

int32_t fletch_mac_end_frame(uint64_t handle) {
    if (handle == 0u) {
        return 0;
    }
        int32_t flushOk = fletch_mac_flush_2d(handle);
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (!flushOk) {
            fletch_mac_clear_2d(handle);
        }
        BOOL clearOk = (flushOk != 0);
        if (clearOk && (ctx->pendingClear || !ctx->hasSubmitted)) {
            clearOk = encode_empty_clear(ctx);
        }
        if (clearOk && ctx->currentCmdBuf == nil && !ctx->offscreen && ctx->currentDrawable != nil) {
            ctx->currentCmdBuf = [ctx->queue commandBuffer];
        }
        int32_t ok = clearOk ? 1 : 0;
        if (clearOk && !ctx->offscreen && ctx->currentDrawable != nil && ctx->currentCmdBuf == nil) {
            ok = 0;
        }
        if (ok != 0 && ctx->currentCmdBuf != nil) {
            id<MTLCommandBuffer> cb = ctx->currentCmdBuf;
            ctx->currentCmdBuf = nil;
            if (!ctx->offscreen && ctx->currentDrawable != nil) {
                [cb presentDrawable:ctx->currentDrawable];
            }
            if (ctx->offscreen) {
                [cb commit];
                [cb waitUntilCompleted];
                if (cb.status != MTLCommandBufferStatusCompleted) {
                    ok = 0;
                }
                ctx->lastSubmittedCmdBuf = nil;
            } else {
                if (ctx->semAcquired && ctx->frameSem != nil) {
                    dispatch_semaphore_t sem = ctx->frameSem;
                    [cb addCompletedHandler:^(id<MTLCommandBuffer> _Nonnull completed) {
                        (void)completed;
                        dispatch_semaphore_signal(sem);
                    }];
                    ctx->semAcquired = NO;
                }
                [cb commit];
                ctx->lastSubmittedCmdBuf = cb;
            }
        } else {
            fletch_mac_clear_2d(handle);
            ctx->currentCmdBuf = nil;
            if (!ctx->offscreen && ctx->semAcquired && ctx->frameSem != nil) {
                dispatch_semaphore_signal(ctx->frameSem);
                ctx->semAcquired = NO;
            }
        }
        ctx->currentDrawable = nil;
        ctx->frameOpen = NO;
        ctx->pendingClear = NO;
        ctx->pendingDepthClear = NO;
        ctx->hasSubmitted = NO;
        return ok;
    }
}

int32_t fletch_mac_offscreen_readback(uint64_t handle, uint8_t *out_rgba, size_t out_len) {
    if (handle == 0u || out_rgba == NULL) {
        return 0;
    }
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (!ctx->offscreen || ctx->offscreenTex == nil) {
            return 0;
        }
        size_t rowBytes = (size_t)ctx->width * 4u;
        size_t needed = rowBytes * (size_t)ctx->height;
        if (out_len < needed) {
            return 0;
        }
        if (ctx->pendingClear || ctx->currentCmdBuf != nil) {
            if (!fletch_mac_end_frame(handle)) {
                return 0;
            }
        }
        [ctx->offscreenTex getBytes:out_rgba
                        bytesPerRow:rowBytes
                         fromRegion:MTLRegionMake2D(0, 0, ctx->width, ctx->height)
                        mipmapLevel:0];
        return 1;
    }
}

int32_t fletch_mac_window_readback(uint64_t handle, uint8_t *out_rgba, size_t out_len) {
    if (handle == 0u || out_rgba == NULL) {
        return 0;
    }
    if (!fletch_mac_flush_2d(handle)) {
        fletch_mac_clear_2d(handle);
        return 0;
    }
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->offscreen) {
            return fletch_mac_offscreen_readback(handle, out_rgba, out_len);
        }
        id<MTLTexture> target = active_target_texture(ctx);
        if (target == nil) return 0;
        id<MTLTexture> readTex = target;
        id<MTLTexture> msaaResolveSrc = nil;
        if (ctx->rtDepth > 0) {
            int32_t rti = ctx->rtStack[ctx->rtDepth - 1];
            if (rti >= 0 && (size_t)rti < ctx->rtLen && ctx->rtSlots[rti].alive) {
                FletchRtSlot *rt = &ctx->rtSlots[rti];
                if (rt->msaaSamples > 1u && rt->msaaColorTex != nil &&
                    (size_t)rt->tex_slot < ctx->texLen && ctx->texSlots[rt->tex_slot].alive) {
                    msaaResolveSrc = rt->msaaColorTex;
                    readTex = ctx->texSlots[rt->tex_slot].tex;
                }
            }
        }
        if (readTex == nil || readTex.sampleCount > 1u) return 0;
        NSUInteger tw = readTex.width;
        NSUInteger th = readTex.height;
        if (tw == 0u || th == 0u || (size_t)tw > SIZE_MAX / 4u || (size_t)th > SIZE_MAX / 4u / (size_t)tw) return 0;
        size_t rowBytes = (size_t)tw * 4u;
        size_t needed = rowBytes * (size_t)th;
        if (out_len < needed) return 0;
        if (active_pending_clear(ctx) || (ctx->rtDepth == 0 && !ctx->hasSubmitted)) {
            if (!encode_empty_clear(ctx)) return 0;
        }
        if (ctx->currentCmdBuf == nil && (msaaResolveSrc != nil || (!ctx->offscreen && ctx->currentDrawable != nil))) {
            ctx->currentCmdBuf = [ctx->queue commandBuffer];
        }
        if (msaaResolveSrc != nil && ctx->currentCmdBuf == nil) {
            return 0;
        }
        if (msaaResolveSrc != nil && ctx->currentCmdBuf != nil) {
            MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
            rp.colorAttachments[0].texture = msaaResolveSrc;
            rp.colorAttachments[0].resolveTexture = readTex;
            rp.colorAttachments[0].loadAction = MTLLoadActionLoad;
            rp.colorAttachments[0].storeAction = MTLStoreActionStoreAndMultisampleResolve;
            id<MTLRenderCommandEncoder> renc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:rp];
            if (renc == nil) {
                id<MTLCommandBuffer> stale = ctx->currentCmdBuf;
                ctx->currentCmdBuf = nil;
                [stale commit];
                [stale waitUntilCompleted];
                return 0;
            }
            [renc endEncoding];
        }
        if (ctx->currentCmdBuf != nil) {
            id<MTLCommandBuffer> cb = ctx->currentCmdBuf;
            ctx->currentCmdBuf = nil;
            [cb commit];
            [cb waitUntilCompleted];
            if (cb.status != MTLCommandBufferStatusCompleted) return 0;
        }
        if (readTex.storageMode == MTLStorageModeMemoryless) {
            return 0;
        } else if (readTex.storageMode == MTLStorageModePrivate) {
            id<MTLBuffer> stg = [ctx->device newBufferWithLength:needed options:MTLResourceStorageModeShared];
            if (stg == nil) return 0;
            id<MTLCommandBuffer> bcb = [ctx->queue commandBuffer];
            if (bcb == nil) return 0;
            id<MTLBlitCommandEncoder> blit = [bcb blitCommandEncoder];
            if (blit == nil) return 0;
            [blit copyFromTexture:readTex
                      sourceSlice:0
                      sourceLevel:0
                     sourceOrigin:MTLOriginMake(0, 0, 0)
                       sourceSize:MTLSizeMake(tw, th, 1)
                         toBuffer:stg
                destinationOffset:0
           destinationBytesPerRow:rowBytes
         destinationBytesPerImage:needed];
            [blit endEncoding];
            [bcb commit];
            [bcb waitUntilCompleted];
            if (bcb.status != MTLCommandBufferStatusCompleted) return 0;
            memcpy(out_rgba, stg.contents, needed);
        } else {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
            if (readTex.storageMode == MTLStorageModeManaged) {
                id<MTLCommandBuffer> bcb = [ctx->queue commandBuffer];
                if (bcb == nil) return 0;
                id<MTLBlitCommandEncoder> blit = [bcb blitCommandEncoder];
                if (blit == nil) return 0;
                [blit synchronizeResource:readTex];
                [blit endEncoding];
                [bcb commit];
                [bcb waitUntilCompleted];
                if (bcb.status != MTLCommandBufferStatusCompleted) return 0;
            }
#pragma clang diagnostic pop
            [readTex getBytes:out_rgba
                  bytesPerRow:rowBytes
                   fromRegion:MTLRegionMake2D(0, 0, tw, th)
                  mipmapLevel:0];
        }
        if (readTex.pixelFormat == MTLPixelFormatBGRA8Unorm) {
            for (size_t i = 0u; i < needed; i += 4u) {
                uint8_t tmp = out_rgba[i];
                out_rgba[i] = out_rgba[i + 2u];
                out_rgba[i + 2u] = tmp;
            }
        }
        return 1;
    }
}

#define FLETCH_AUDIO_BUF_COUNT 3
#define FLETCH_AUDIO_BUF_FRAMES 1024u

typedef struct FletchAudioCtx {
    os_unfair_lock lock;
    float *ring;
    uint32_t cap_frames;
    uint32_t read_pos;
    uint32_t write_pos;
    uint32_t count_frames;
    uint32_t sample_rate;
    int32_t stopping;
    int32_t queue_live;
    AudioQueueRef queue;
    AudioQueueBufferRef bufs[FLETCH_AUDIO_BUF_COUNT];
} FletchAudioCtx;

static uint32_t fletch_audio_pull_locked(FletchAudioCtx *ac, float *dst, uint32_t frames) {
    uint32_t got = 0u;
    os_unfair_lock_lock(&ac->lock);
    uint32_t avail = ac->count_frames;
    uint32_t take = (frames < avail) ? frames : avail;
    for (uint32_t i = 0u; i < take; i++) {
        uint32_t idx = ac->read_pos * 2u;
        dst[i * 2u] = ac->ring[idx];
        dst[i * 2u + 1u] = ac->ring[idx + 1u];
        ac->read_pos = (ac->read_pos + 1u) % ac->cap_frames;
    }
    ac->count_frames -= take;
    got = take;
    os_unfair_lock_unlock(&ac->lock);
    for (uint32_t i = got; i < frames; i++) {
        dst[i * 2u] = 0.0f;
        dst[i * 2u + 1u] = 0.0f;
    }
    return got;
}

static void fletch_audio_queue_cb(
    void *in_user_data,
    AudioQueueRef in_aq,
    AudioQueueBufferRef in_buf
) {
    FletchAudioCtx *ac = (FletchAudioCtx *)in_user_data;
    if (ac == NULL) {
        return;
    }
    os_unfair_lock_lock(&ac->lock);
    int32_t stopping = ac->stopping;
    os_unfair_lock_unlock(&ac->lock);
    if (stopping) {
        return;
    }
    float *out = (float *)in_buf->mAudioData;
    (void)fletch_audio_pull_locked(ac, out, FLETCH_AUDIO_BUF_FRAMES);
    in_buf->mAudioDataByteSize = FLETCH_AUDIO_BUF_FRAMES * 2u * (uint32_t)sizeof(float);
    AudioQueueEnqueueBuffer(in_aq, in_buf, 0u, NULL);
}

uint64_t fletch_mac_audio_create(uint32_t sample_rate, int32_t headless_null) {
    uint32_t sr = (sample_rate == 0u) ? 48000u : sample_rate;
    FletchAudioCtx *ac = calloc(1u, sizeof(FletchAudioCtx));
    if (ac == NULL) {
        return 0u;
    }
    ac->lock = OS_UNFAIR_LOCK_INIT;
    ac->sample_rate = sr;
    ac->cap_frames = sr; // 1 second stereo ring buffer
    ac->ring = calloc((size_t)ac->cap_frames * 2u, sizeof(float));
    if (ac->ring == NULL) {
        free(ac);
        return 0u;
    }
    if (!headless_null) {
        AudioStreamBasicDescription fmt;
        memset(&fmt, 0, sizeof(fmt));
        fmt.mSampleRate = (Float64)sr;
        fmt.mFormatID = kAudioFormatLinearPCM;
        fmt.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
        fmt.mBytesPerPacket = 8u;
        fmt.mFramesPerPacket = 1u;
        fmt.mBytesPerFrame = 8u;
        fmt.mChannelsPerFrame = 2u;
        fmt.mBitsPerChannel = 32u;

        AudioQueueRef aq = NULL;
        OSStatus st = AudioQueueNewOutput(&fmt, fletch_audio_queue_cb, ac, NULL, NULL, 0u, &aq);
        if (st == noErr && aq != NULL) {
            ac->queue = aq;
            BOOL ok = YES;
            UInt32 bufBytes = FLETCH_AUDIO_BUF_FRAMES * 2u * (UInt32)sizeof(float);
            for (int i = 0; i < FLETCH_AUDIO_BUF_COUNT; i++) {
                st = AudioQueueAllocateBuffer(aq, bufBytes, &ac->bufs[i]);
                if (st != noErr || ac->bufs[i] == NULL) {
                    ok = NO;
                    break;
                }
                memset(ac->bufs[i]->mAudioData, 0, bufBytes);
                ac->bufs[i]->mAudioDataByteSize = bufBytes;
                st = AudioQueueEnqueueBuffer(aq, ac->bufs[i], 0u, NULL);
                if (st != noErr) {
                    ok = NO;
                    break;
                }
            }
            if (ok && AudioQueueStart(aq, NULL) == noErr) {
                ac->queue_live = 1;
            } else {
                ac->stopping = 1;
                AudioQueueStop(aq, true);
                AudioQueueDispose(aq, true);
                ac->queue = NULL;
                ac->stopping = 0;
            }
        }
    }
    return (uint64_t)(uintptr_t)ac;
}

void fletch_mac_audio_destroy(uint64_t handle) {
    if (handle == 0u) {
        return;
    }
    FletchAudioCtx *ac = (FletchAudioCtx *)(uintptr_t)handle;
    os_unfair_lock_lock(&ac->lock);
    ac->stopping = 1;
    AudioQueueRef aq = ac->queue;
    ac->queue = NULL;
    ac->queue_live = 0;
    os_unfair_lock_unlock(&ac->lock);
    if (aq != NULL) {
        AudioQueueStop(aq, true);
        AudioQueueDispose(aq, true);
    }
    free(ac->ring);
    ac->ring = NULL;
    free(ac);
}

int32_t fletch_mac_audio_is_live(uint64_t handle) {
    if (handle == 0u) {
        return 0;
    }
    FletchAudioCtx *ac = (FletchAudioCtx *)(uintptr_t)handle;
    os_unfair_lock_lock(&ac->lock);
    int32_t live = ac->queue_live;
    os_unfair_lock_unlock(&ac->lock);
    return live;
}

uint32_t fletch_mac_audio_push(uint64_t handle, const float *pcm, size_t sample_count) {
    if (handle == 0u || pcm == NULL || sample_count < 2u) {
        return 0u;
    }
    FletchAudioCtx *ac = (FletchAudioCtx *)(uintptr_t)handle;
    size_t req_sz = sample_count / 2u;
    uint32_t req_frames = (req_sz > (size_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)req_sz;
    uint32_t pushed = 0u;
    os_unfair_lock_lock(&ac->lock);
    uint32_t space = ac->cap_frames - ac->count_frames;
    uint32_t take = (req_frames < space) ? req_frames : space;
    for (uint32_t i = 0u; i < take; i++) {
        uint32_t dst_idx = ac->write_pos * 2u;
        ac->ring[dst_idx] = pcm[i * 2u];
        ac->ring[dst_idx + 1u] = pcm[i * 2u + 1u];
        ac->write_pos = (ac->write_pos + 1u) % ac->cap_frames;
    }
    ac->count_frames += take;
    pushed = take;
    os_unfair_lock_unlock(&ac->lock);
    return pushed;
}

uint32_t fletch_mac_audio_pull_test(uint64_t handle, float *out_pcm, size_t sample_count) {
    if (handle == 0u || out_pcm == NULL || sample_count < 2u) {
        return 0u;
    }
    FletchAudioCtx *ac = (FletchAudioCtx *)(uintptr_t)handle;
    size_t req_sz = sample_count / 2u;
    uint32_t req_frames = (req_sz > (size_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)req_sz;
    return fletch_audio_pull_locked(ac, out_pcm, req_frames);
}

uint32_t fletch_mac_audio_queued_frames(uint64_t handle) {
    if (handle == 0u) {
        return 0u;
    }
    FletchAudioCtx *ac = (FletchAudioCtx *)(uintptr_t)handle;
    os_unfair_lock_lock(&ac->lock);
    uint32_t q = ac->count_frames;
    os_unfair_lock_unlock(&ac->lock);
    return q;
}

static void fletch_mac_stop_haptic_player(id __strong *slot) {
    if (@available(macOS 11.0, *)) {
        id<CHHapticPatternPlayer> pl = (id<CHHapticPatternPlayer>)(*slot);
        if (pl != nil) {
            NSError *stopErr = nil;
            @try { [pl stopAtTime:CHHapticTimeImmediate error:&stopErr]; } @catch (NSException *ignored) { (void)ignored; }
            (void)stopErr;
            *slot = nil;
        }
    }
}

static void fletch_mac_clear_haptic_slot(FletchMacCtx *ctx, int hi) {
    if (@available(macOS 11.0, *)) {
        fletch_mac_stop_haptic_player(&ctx->hapticPlayersL[hi]);
        fletch_mac_stop_haptic_player(&ctx->hapticPlayersR[hi]);
        CHHapticEngine *el = (CHHapticEngine *)ctx->hapticEnginesL[hi];
        CHHapticEngine *er = (CHHapticEngine *)ctx->hapticEnginesR[hi];
        if (el != nil) {
            @try { [el stopWithCompletionHandler:nil]; } @catch (NSException *ignored) { (void)ignored; }
            ctx->hapticEnginesL[hi] = nil;
        }
        if (er != nil) {
            @try { [er stopWithCompletionHandler:nil]; } @catch (NSException *ignored) { (void)ignored; }
            ctx->hapticEnginesR[hi] = nil;
        }
        ctx->hapticControllers[hi] = nil;
        ctx->hapticUsingDefault[hi] = NO;
    }
}

static int32_t fletch_mac_play_haptic_on(FletchMacCtx *ctx, uint32_t pad, int side, float mag, float sharpness, float dur) {
    if (@available(macOS 11.0, *)) {
        CHHapticEngine *eng = (CHHapticEngine *)(side == 0 ? ctx->hapticEnginesL[pad] : ctx->hapticEnginesR[pad]);
        if (eng == nil) return 0;
        id __strong *playerSlot = side == 0 ? &ctx->hapticPlayersL[pad] : &ctx->hapticPlayersR[pad];
        fletch_mac_stop_haptic_player(playerSlot);
        @try {
            NSError *err = nil;
            [eng startAndReturnError:&err];
            if (err != nil) return 0;
            CHHapticEventParameter *ip = [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticIntensity value:mag];
            CHHapticEventParameter *sp = [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticSharpness value:sharpness];
            CHHapticEvent *ev = [[CHHapticEvent alloc] initWithEventType:CHHapticEventTypeHapticContinuous parameters:@[ip, sp] relativeTime:0.0 duration:(NSTimeInterval)dur];
            CHHapticPattern *pat = [[CHHapticPattern alloc] initWithEvents:@[ev] parameters:@[] error:&err];
            if (err != nil || pat == nil) return 0;
            id<CHHapticPatternPlayer> player = [eng createPlayerWithPattern:pat error:&err];
            if (err != nil || player == nil) return 0;
            [player startAtTime:CHHapticTimeImmediate error:&err];
            if (err == nil) {
                *playerSlot = player;
                return 1;
            }
        } @catch (NSException *ignored) {
            (void)ignored;
        }
    }
    return 0;
}

int32_t fletch_mac_set_gamepad_vibration(uint64_t handle, uint32_t pad, float left_motor, float right_motor, float duration_sec) {
    if (handle == 0u || pad >= 4u) return 0;
    @autoreleasepool {
        if (@available(macOS 11.0, *)) {
            FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
            NSArray<GCController *> *controllers = [GCController controllers];
            for (int hi = 0; hi < 4; hi++) {
                id cached = ctx->hapticControllers[hi];
                if (cached == nil) continue;
                BOOL alive = NO;
                for (GCController *c in controllers) {
                    if (c.extendedGamepad != nil && c == cached) { alive = YES; break; }
                }
                if (!alive) fletch_mac_clear_haptic_slot(ctx, hi);
            }
            uint32_t idx = 0u;
            GCController *target = nil;
            for (GCController *ctrl in controllers) {
                if (ctrl.extendedGamepad == nil) continue;
                if (idx == pad) { target = ctrl; break; }
                idx += 1u;
            }
            if (target == nil || target.haptics == nil) return 0;
            if (ctx->hapticControllers[pad] != target) {
                fletch_mac_clear_haptic_slot(ctx, (int)pad);
                int oldSlot = -1;
                for (int hi = 0; hi < 4; hi++) {
                    if (hi != (int)pad && ctx->hapticControllers[hi] == target) { oldSlot = hi; break; }
                }
                if (oldSlot >= 0) {
                    ctx->hapticEnginesL[pad] = ctx->hapticEnginesL[oldSlot];
                    ctx->hapticEnginesR[pad] = ctx->hapticEnginesR[oldSlot];
                    ctx->hapticPlayersL[pad] = ctx->hapticPlayersL[oldSlot];
                    ctx->hapticPlayersR[pad] = ctx->hapticPlayersR[oldSlot];
                    ctx->hapticUsingDefault[pad] = ctx->hapticUsingDefault[oldSlot];
                    ctx->hapticEnginesL[oldSlot] = nil;
                    ctx->hapticEnginesR[oldSlot] = nil;
                    ctx->hapticPlayersL[oldSlot] = nil;
                    ctx->hapticPlayersR[oldSlot] = nil;
                    ctx->hapticControllers[oldSlot] = nil;
                    ctx->hapticUsingDefault[oldSlot] = NO;
                }
                ctx->hapticControllers[pad] = target;
            }
            float lm = isfinite(left_motor) ? (left_motor < 0.0f ? 0.0f : (left_motor > 1.0f ? 1.0f : left_motor)) : 0.0f;
            float rm = isfinite(right_motor) ? (right_motor < 0.0f ? 0.0f : (right_motor > 1.0f ? 1.0f : right_motor)) : 0.0f;
            float dur = isfinite(duration_sec) ? (duration_sec < 0.0f ? 0.0f : (duration_sec > 60.0f ? 60.0f : duration_sec)) : 0.0f;
            if (dur <= 0.0f || (lm == 0.0f && rm == 0.0f)) {
                fletch_mac_stop_haptic_player(&ctx->hapticPlayersL[pad]);
                fletch_mac_stop_haptic_player(&ctx->hapticPlayersR[pad]);
                return 1;
            }
            if (ctx->hapticUsingDefault[pad]) {
                float mag = lm > rm ? lm : rm;
                float sharp = rm > lm ? 0.65f : 0.30f;
                return fletch_mac_play_haptic_on(ctx, pad, 0, mag, sharp, dur);
            }
            int32_t played = 0;
            for (int side = 0; side < 2; side++) {
                float mag = side == 0 ? lm : rm;
                if (mag <= 0.0f) {
                    fletch_mac_stop_haptic_player(side == 0 ? &ctx->hapticPlayersL[pad] : &ctx->hapticPlayersR[pad]);
                    continue;
                }
                CHHapticEngine *eng = (CHHapticEngine *)(side == 0 ? ctx->hapticEnginesL[pad] : ctx->hapticEnginesR[pad]);
                if (eng == nil) {
                    GCHapticsLocality loc = side == 0 ? GCHapticsLocalityLeftHandle : GCHapticsLocalityRightHandle;
                    eng = [target.haptics createEngineWithLocality:loc];
                    if (eng == nil) continue;
                    eng.resetHandler = ^{};
                    eng.stoppedHandler = ^(CHHapticEngineStoppedReason reason) { (void)reason; };
                    if (side == 0) ctx->hapticEnginesL[pad] = eng;
                    else ctx->hapticEnginesR[pad] = eng;
                }
                if (fletch_mac_play_haptic_on(ctx, pad, side, mag, (side == 0 ? 0.25f : 0.75f), dur)) {
                    played = 1;
                }
            }
            if (played == 0 && ctx->hapticEnginesL[pad] == nil && ctx->hapticEnginesR[pad] == nil) {
                CHHapticEngine *defEng = [target.haptics createEngineWithLocality:GCHapticsLocalityDefault];
                if (defEng != nil) {
                    defEng.resetHandler = ^{};
                    defEng.stoppedHandler = ^(CHHapticEngineStoppedReason reason) { (void)reason; };
                    ctx->hapticEnginesL[pad] = defEng;
                    ctx->hapticUsingDefault[pad] = YES;
                    float mag = lm > rm ? lm : rm;
                    float sharp = rm > lm ? 0.65f : 0.30f;
                    played = fletch_mac_play_haptic_on(ctx, pad, 0, mag, sharp, dur);
                }
            }
            return played;
        }
        (void)pad; (void)left_motor; (void)right_motor; (void)duration_sec;
        return 0;
    }
}

uint32_t fletch_mac_poll_gamepads(FletchMacGamepad *out_pads, size_t cap) {
    if (out_pads == NULL || cap == 0u) {
        return 0u;
    }
    size_t max_pads = cap < 4u ? cap : 4u;
    memset(out_pads, 0, max_pads * sizeof(FletchMacGamepad));
    @autoreleasepool {
        NSArray<GCController *> *controllers = [GCController controllers];
        uint32_t count = 0u;
        for (GCController *ctrl in controllers) {
            if ((size_t)count >= max_pads) {
                break;
            }
            GCExtendedGamepad *gp = ctrl.extendedGamepad;
            if (gp == nil) {
                continue;
            }
            FletchMacGamepad *dst = &out_pads[count];
            dst->connected = 1u;
            NSString *vendor = ctrl.vendorName != nil ? ctrl.vendorName : @"GameController";
            const char *cstr = [vendor UTF8String];
            if (cstr != NULL) {
                size_t len = strnlen(cstr, 63u);
                memcpy(dst->name, cstr, len);
                dst->name[len] = 0u;
            }
            dst->buttons[0] = gp.buttonA.pressed ? 1u : 0u;
            dst->buttons[1] = gp.buttonB.pressed ? 1u : 0u;
            dst->buttons[2] = gp.buttonX.pressed ? 1u : 0u;
            dst->buttons[3] = gp.buttonY.pressed ? 1u : 0u;
            dst->buttons[4] = gp.leftShoulder.pressed ? 1u : 0u;
            dst->buttons[5] = gp.rightShoulder.pressed ? 1u : 0u;
            if (gp.buttonOptions != nil) {
                dst->buttons[6] = gp.buttonOptions.pressed ? 1u : 0u;
            }
            dst->buttons[7] = gp.buttonMenu.pressed ? 1u : 0u;
            if (gp.buttonHome != nil) {
                dst->buttons[8] = gp.buttonHome.pressed ? 1u : 0u;
            }
            if (gp.leftThumbstickButton != nil) {
                dst->buttons[9] = gp.leftThumbstickButton.pressed ? 1u : 0u;
            }
            if (gp.rightThumbstickButton != nil) {
                dst->buttons[10] = gp.rightThumbstickButton.pressed ? 1u : 0u;
            }
            dst->buttons[11] = gp.dpad.up.pressed ? 1u : 0u;
            dst->buttons[12] = gp.dpad.right.pressed ? 1u : 0u;
            dst->buttons[13] = gp.dpad.down.pressed ? 1u : 0u;
            dst->buttons[14] = gp.dpad.left.pressed ? 1u : 0u;
            dst->buttons[15] = 0u;
            dst->axes[0] = gp.leftThumbstick.xAxis.value;
            dst->axes[1] = -gp.leftThumbstick.yAxis.value;
            dst->axes[2] = gp.rightThumbstick.xAxis.value;
            dst->axes[3] = -gp.rightThumbstick.yAxis.value;
            dst->axes[4] = gp.leftTrigger.value;
            dst->axes[5] = gp.rightTrigger.value;
            count += 1u;
        }
        return count;
    }
}

static int32_t fletch_mac_is_safe_url(const char *url) {
    if (url == NULL) return 0;
    size_t n = strnlen(url, 2049u);
    if (n == 0u || n > 2048u) return 0;
    for (size_t i = 0u; i < n; i++) {
        unsigned char b = (unsigned char)url[i];
        if (b <= 0x20u || b == 0x7Fu || b == '"' || b == '\'' || b == '`') return 0;
    }
    if (n > 7u && strncasecmp(url, "http://", 7u) == 0) return 1;
    if (n > 8u && strncasecmp(url, "https://", 8u) == 0) return 1;
    if (n > 7u && strncasecmp(url, "mailto:", 7u) == 0) return 1;
    return 0;
}

static int32_t fletch_mac_is_safe_app_name(const char *name) {
    if (name == NULL) return 0;
    size_t n = strnlen(name, 129u);
    if (n == 0u || n > 128u) return 0;
    if ((n == 1u && name[0] == '.') || (n == 2u && name[0] == '.' && name[1] == '.')) return 0;
    if (name[0] == ' ' || name[n - 1u] == ' ') return 0;
    for (size_t i = 0u; i < n; i++) {
        unsigned char b = (unsigned char)name[i];
        int ok = (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z') || (b >= '0' && b <= '9')
            || b == '.' || b == '_' || b == '-' || b == ' ';
        if (!ok) return 0;
    }
    return 1;
}

int32_t fletch_mac_clipboard_get(uint8_t *out_utf8, size_t cap) {
    if (out_utf8 == NULL || cap == 0u) return 0;
    @autoreleasepool {
        NSPasteboard *pb = [NSPasteboard generalPasteboard];
        NSString *s = [pb stringForType:NSPasteboardTypeString];
        if (s == nil) return 0;
        const char *utf8 = [s UTF8String];
        if (utf8 == NULL) return 0;
        size_t len = strlen(utf8);
        size_t cp = len < cap ? len : cap;
        if (cp > 0u) memcpy(out_utf8, utf8, cp);
        return (cp > (size_t)INT32_MAX) ? INT32_MAX : (int32_t)cp;
    }
}

int32_t fletch_mac_clipboard_set(const uint8_t *utf8, size_t len) {
    @autoreleasepool {
        NSString *s = @"";
        if (utf8 != NULL && len > 0u) {
            s = [[NSString alloc] initWithBytes:utf8 length:len encoding:NSUTF8StringEncoding];
            if (s == nil) return 0;
        }
        NSPasteboard *pb = [NSPasteboard generalPasteboard];
        [pb clearContents];
        return [pb setString:s forType:NSPasteboardTypeString] ? 1 : 0;
    }
}

static NSArray<NSString *> *fletch_mac_parse_filter_exts(const char *filter_spec) {
    if (filter_spec == NULL || filter_spec[0] == '\0') return nil;
    NSMutableArray<NSString *> *exts = [NSMutableArray array];
    NSString *spec = [NSString stringWithUTF8String:filter_spec];
    if (spec == nil) return nil;
    for (NSString *entry in [spec componentsSeparatedByString:@";"]) {
        NSRange bar = [entry rangeOfString:@"|"];
        if (bar.location == NSNotFound) continue;
        NSString *list = [entry substringFromIndex:bar.location + 1u];
        for (NSString *raw in [list componentsSeparatedByString:@","]) {
            NSString *ext = [raw stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
            if (ext.length > 0u && ![ext isEqualToString:@"*"]) {
                [exts addObject:ext];
            }
        }
    }
    return exts.count > 0u ? exts : nil;
}

int32_t fletch_mac_file_dialog(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec,
    uint8_t *out_utf8,
    size_t cap
) {
    if (out_utf8 == NULL || cap == 0u) return 0;
    @autoreleasepool {
        NSSavePanel *panel = is_save ? [NSSavePanel savePanel] : [NSOpenPanel openPanel];
        if (!is_save) {
            NSOpenPanel *op = (NSOpenPanel *)panel;
            op.canChooseFiles = YES;
            op.canChooseDirectories = NO;
            op.allowsMultipleSelection = NO;
        }
        if (title != NULL && title[0] != '\0') {
            NSString *t = [NSString stringWithUTF8String:title];
            if (t != nil) panel.title = t;
        }
        if (default_dir != NULL && default_dir[0] != '\0') {
            NSString *d = [NSString stringWithUTF8String:default_dir];
            if (d != nil) panel.directoryURL = [NSURL fileURLWithPath:d isDirectory:YES];
        }
        if (is_save && default_name != NULL && default_name[0] != '\0') {
            NSString *fn = [NSString stringWithUTF8String:default_name];
            if (fn != nil) panel.nameFieldStringValue = fn;
        }
        NSArray<NSString *> *exts = fletch_mac_parse_filter_exts(filter_spec);
        if (exts != nil) {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
            panel.allowedFileTypes = exts;
#pragma clang diagnostic pop
        }
        NSModalResponse resp = [panel runModal];
        if (resp != NSModalResponseOK || panel.URL == nil) return 0;
        const char *path = panel.URL.fileSystemRepresentation;
        if (path == NULL) return 0;
        size_t len = strlen(path);
        if (len > cap) return 0;
        memcpy(out_utf8, path, len);
        return (int32_t)len;
    }
}

static NSLock *fletch_mac_dlg_lock(void) {
    static NSLock *lock = nil;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ lock = [[NSLock alloc] init]; });
    return lock;
}

static int32_t g_fletch_mac_dlg_status = 0; // 0=Idle, 1=Pending, 2=Ready, 3=Cancelled
static char g_fletch_mac_dlg_path[4096];
static size_t g_fletch_mac_dlg_len = 0u;

int32_t fletch_mac_file_dialog_begin(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec
) {
    @autoreleasepool {
        NSLock *lock = fletch_mac_dlg_lock();
        [lock lock];
        if (g_fletch_mac_dlg_status == 1) {
            [lock unlock];
            return 0;
        }
        g_fletch_mac_dlg_status = 1;
        g_fletch_mac_dlg_len = 0u;
        g_fletch_mac_dlg_path[0] = '\0';
        [lock unlock];

        NSString *titleStr = (title != NULL && title[0] != '\0') ? [NSString stringWithUTF8String:title] : nil;
        NSString *dirStr = (default_dir != NULL && default_dir[0] != '\0') ? [NSString stringWithUTF8String:default_dir] : nil;
        NSString *nameStr = (is_save && default_name != NULL && default_name[0] != '\0') ? [NSString stringWithUTF8String:default_name] : nil;
        NSArray<NSString *> *exts = fletch_mac_parse_filter_exts(filter_spec);

        dispatch_async(dispatch_get_main_queue(), ^{
            @autoreleasepool {
                NSSavePanel *panel = is_save ? [NSSavePanel savePanel] : [NSOpenPanel openPanel];
                if (!is_save) {
                    NSOpenPanel *op = (NSOpenPanel *)panel;
                    op.canChooseFiles = YES;
                    op.canChooseDirectories = NO;
                    op.allowsMultipleSelection = NO;
                }
                if (titleStr != nil) panel.title = titleStr;
                if (dirStr != nil) panel.directoryURL = [NSURL fileURLWithPath:dirStr isDirectory:YES];
                if (nameStr != nil) panel.nameFieldStringValue = nameStr;
                if (exts != nil) {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
                    panel.allowedFileTypes = exts;
#pragma clang diagnostic pop
                }
                [panel beginWithCompletionHandler:^(NSModalResponse resp) {
                    [lock lock];
                    if (resp == NSModalResponseOK && panel.URL != nil) {
                        const char *p = panel.URL.fileSystemRepresentation;
                        size_t n = (p != NULL) ? strnlen(p, sizeof(g_fletch_mac_dlg_path) - 1u) : 0u;
                        if (n > 0u) {
                            memcpy(g_fletch_mac_dlg_path, p, n);
                            g_fletch_mac_dlg_path[n] = '\0';
                            g_fletch_mac_dlg_len = n;
                            g_fletch_mac_dlg_status = 2;
                        } else {
                            g_fletch_mac_dlg_status = 3;
                        }
                    } else {
                        g_fletch_mac_dlg_status = 3;
                    }
                    [lock unlock];
                }];
            }
        });
        return 1;
    }
}

int32_t fletch_mac_file_dialog_poll(uint8_t *out_utf8, size_t cap, int32_t *out_status, size_t out_status_len) {
    NSLock *lock = fletch_mac_dlg_lock();
    [lock lock];
    int32_t st = g_fletch_mac_dlg_status;
    int32_t wrote = 0;
    if (st == 2) {
        size_t cp = (out_utf8 != NULL && g_fletch_mac_dlg_len <= cap) ? g_fletch_mac_dlg_len : 0u;
        if (cp > 0u) {
            memcpy(out_utf8, g_fletch_mac_dlg_path, cp);
            wrote = (int32_t)cp;
        }
        g_fletch_mac_dlg_status = 0;
        g_fletch_mac_dlg_len = 0u;
    } else if (st == 3) {
        g_fletch_mac_dlg_status = 0;
        g_fletch_mac_dlg_len = 0u;
    }
    [lock unlock];
    if (out_status != NULL && out_status_len > 0u) *out_status = st;
    return wrote;
}

int32_t fletch_mac_shell_open_url(const char *url) {
    if (!fletch_mac_is_safe_url(url)) return 0;
    @autoreleasepool {
        NSString *s = [NSString stringWithUTF8String:url];
        if (s == nil) return 0;
        NSURL *u = [NSURL URLWithString:s];
        if (u == nil) return 0;
        return [[NSWorkspace sharedWorkspace] openURL:u] ? 1 : 0;
    }
}

int32_t fletch_mac_app_data_dir(const char *app_name, uint8_t *out_utf8, size_t cap) {
    if (!fletch_mac_is_safe_app_name(app_name) || out_utf8 == NULL || cap == 0u) return 0;
    @autoreleasepool {
        NSArray<NSString *> *dirs = NSSearchPathForDirectoriesInDomains(
            NSApplicationSupportDirectory,
            NSUserDomainMask,
            YES
        );
        if (dirs == nil || dirs.count == 0u) return 0;
        NSString *leaf = [NSString stringWithUTF8String:app_name];
        if (leaf == nil) return 0;
        NSString *full = [dirs[0] stringByAppendingPathComponent:leaf];
        const char *utf8 = [full UTF8String];
        if (utf8 == NULL) return 0;
        size_t len = strlen(utf8);
        if (len > cap) return 0;
        memcpy(out_utf8, utf8, len);
        return (int32_t)len;
    }
}

int32_t fletch_mac_poll_dropped_file(uint64_t handle, uint8_t *out_utf8, size_t cap) {
    if (handle == 0u || out_utf8 == NULL || cap == 0u) return 0;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->dropCount == 0u) return 0;
        const char *p = ctx->dropPaths[ctx->dropHead];
        size_t len = strnlen(p, 1023u);
        size_t cp = len < cap ? len : cap;
        if (cp > 0u) memcpy(out_utf8, p, cp);
        ctx->dropHead = (ctx->dropHead + 1u) % 32u;
        ctx->dropCount -= 1u;
        return (int32_t)cp;
    }
}

int32_t fletch_mac_get_ime_preedit(uint64_t handle, uint8_t *out_utf8, size_t cap, uint32_t *cursor_out, size_t cursor_out_len) {
    if (cursor_out != NULL && cursor_out_len > 0u) *cursor_out = 0u;
    if (handle == 0u || out_utf8 == NULL || cap == 0u) return 0;
    @autoreleasepool {
        FletchMacCtx *ctx = (__bridge FletchMacCtx *)(void *)(uintptr_t)handle;
        size_t len = strnlen(ctx->imePreedit, sizeof(ctx->imePreedit) - 1u);
        if (len == 0u) return 0;
        size_t cp = fletch_mac_utf8_trunc_len(ctx->imePreedit, len, cap);
        if (cp > 0u) memcpy(out_utf8, ctx->imePreedit, cp);
        if (cursor_out != NULL && cursor_out_len > 0u) {
            *cursor_out = fletch_mac_utf8_snap_cursor(ctx->imePreedit, cp, (size_t)ctx->imeCursor);
        }
        return (int32_t)cp;
    }
}
