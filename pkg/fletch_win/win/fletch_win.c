// Windows native backend shim: Win32 + D3D11 (WARP fallback) + HLSL 5.0 + WASAPI + XInput.
#include "fletch_win.h"

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef COBJMACROS
#define COBJMACROS
#endif

#include <windows.h>
#include <commdlg.h>
#include <imm.h>
#include <shellapi.h>
#include <mmreg.h>
#include <audioclient.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi.h>
#include <mmdeviceapi.h>
#include <objbase.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <xinput.h>

#define FLETCH_WIN_EV_CAP 512u
#define FLETCH_WIN_EV_KEY_DOWN 1u
#define FLETCH_WIN_EV_KEY_UP 2u
#define FLETCH_WIN_EV_KEY_REPEAT 3u
#define FLETCH_WIN_EV_CHAR 4u
#define FLETCH_WIN_EV_MOUSE_DOWN 5u
#define FLETCH_WIN_EV_MOUSE_UP 6u
#define FLETCH_WIN_EV_MOUSE_MOVE 7u
#define FLETCH_WIN_EV_MOUSE_WHEEL 8u
#define FLETCH_WIN_EV_RESIZE 9u
#define FLETCH_WIN_EV_CLOSE 10u

static const GUID kFletchClsidMMDeviceEnumerator = {
    0xbcde0395u, 0xe52fu, 0x467cu, { 0x8eu, 0x3du, 0xc4u, 0x57u, 0x92u, 0x91u, 0x69u, 0x2eu }
};
static const GUID kFletchIidIMMDeviceEnumerator = {
    0xa95664d2u, 0x9614u, 0x4f35u, { 0xa7u, 0x46u, 0xdeu, 0x8du, 0xb6u, 0x36u, 0x17u, 0xe6u }
};
static const GUID kFletchIidIAudioClient = {
    0x1cb9ad4cu, 0xdbfau, 0x4c32u, { 0xb1u, 0x78u, 0xc2u, 0xf5u, 0x68u, 0xa7u, 0x03u, 0xb2u }
};
static const GUID kFletchIidIAudioRenderClient = {
    0xf294acfcu, 0x3146u, 0x4483u, { 0xa7u, 0xbfu, 0xadu, 0xdcu, 0xa7u, 0xc2u, 0x60u, 0xe2u }
};
static const GUID kFletchSubtypeIeeeFloat = {
    0x00000003u, 0x0000u, 0x0010u, { 0x80u, 0x00u, 0x00u, 0xaau, 0x00u, 0x38u, 0x9bu, 0x71u }
};
static const GUID kFletchIidID3D11Texture2D = {
    0x6f15aaf2u, 0xd208u, 0x4e89u, { 0x9au, 0xb4u, 0x48u, 0x95u, 0x35u, 0xd3u, 0x4fu, 0x9cu }
};

static const char *const kFletchHlsl2D =
    "cbuffer U2D : register(b0) {\n"
    "    float viewport_w;\n"
    "    float viewport_h;\n"
    "    float pad0;\n"
    "    float pad1;\n"
    "};\n"
    "struct VSIn {\n"
    "    float2 pos : POSITION;\n"
    "    float2 uv  : TEXCOORD0;\n"
    "    float4 col : COLOR0;\n"
    "};\n"
    "struct VSOut {\n"
    "    float4 pos : SV_POSITION;\n"
    "    float2 uv  : TEXCOORD0;\n"
    "    float4 col : COLOR0;\n"
    "};\n"
    "VSOut vs_main(VSIn v) {\n"
    "    VSOut o;\n"
    "    float nx = (v.pos.x / viewport_w) * 2.0 - 1.0;\n"
    "    float ny = 1.0 - (v.pos.y / viewport_h) * 2.0;\n"
    "    o.pos = float4(nx, ny, 0.0, 1.0);\n"
    "    o.uv = v.uv;\n"
    "    o.col = v.col;\n"
    "    return o;\n"
    "}\n";

static const char *const kFletchHlsl3D =
    "cbuffer U3D : register(b0) {\n"
    "    float4 mvp_x; float4 mvp_y; float4 mvp_z; float4 mvp_w;\n"
    "    float4 camera_pos;\n"
    "    float4 ambient;\n"
    "    float4 mat_albedo;\n"
    "    float4 mat_pbr;\n"
    "    float4 mat_emissive;\n"
    "    float4 l0_pk; float4 l0_dr; float4 l0_ci; float4 l0_cp;\n"
    "    float4 l1_pk; float4 l1_dr; float4 l1_ci; float4 l1_cp;\n"
    "    float4 l2_pk; float4 l2_dr; float4 l2_ci; float4 l2_cp;\n"
    "    float4 l3_pk; float4 l3_dr; float4 l3_ci; float4 l3_cp;\n"
    "};\n"
    "cbuffer CBEnv : register(b1) {\n"
    "    float4 lvp_x; float4 lvp_y; float4 lvp_z; float4 lvp_w;\n"
    "    float4 shadow_params; float4 sky_zenith; float4 sky_horizon; float4 sky_ground; float4 sun_dir_ibl;\n"
    "};\n"
    "cbuffer CBExt3D : register(b2) {\n"
    "    float4 ext_pbr;\n"
    "    float4 ext_sss;\n"
    "    float4 ext_fog_color_mode;\n"
    "    float4 ext_fog_params;\n"
    "    float4 ext_fog_height;\n"
    "    float4 ext_lvp1_x; float4 ext_lvp1_y; float4 ext_lvp1_z; float4 ext_lvp1_w;\n"
    "    float4 ext_csm_params;\n"
    "    float4 ext_extra_meta;\n"
    "    float4 ext_extra_lights[48];\n"
    "};\n"
    "bool ext_is_active() {\n"
    "    return ext_pbr.x > 0.5 || ext_pbr.y > 0.0 || ext_pbr.w > 0.0 ||\n"
    "           ext_fog_color_mode.w > 0.5 || ext_extra_meta.x > 0.5 ||\n"
    "           ext_csm_params.x > 0.5 || ext_csm_params.z > 0.0;\n"
    "}\n"
    "struct VSIn {\n"
    "    float3 pos : POSITION;\n"
    "    float3 nrm : NORMAL;\n"
    "    float2 uv  : TEXCOORD0;\n"
    "    float4 col : COLOR0;\n"
    "};\n"
    "struct VSOut {\n"
    "    float4 pos   : SV_POSITION;\n"
    "    float2 uv    : TEXCOORD0;\n"
    "    float3 other : TEXCOORD1;\n"
    "    float3 dir0  : TEXCOORD2;\n"
    "    float3 wpos  : TEXCOORD3;\n"
    "    float3 wnrm  : TEXCOORD4;\n"
    "    float3 base_rgb : TEXCOORD5;\n"
    "    float  alpha : TEXCOORD6;\n"
    "};\n"
    "float3 eval_light(float3 wpos, float3 nn, float3 vdir, float3 base_rgb, float diff_factor, float3 spec_tint, float shininess, float mat_spec, float4 pk, float4 dr, float4 ci, float4 cp) {\n"
    "    int kind = (int)(pk.w + 0.5);\n"
    "    if (kind == 0) return float3(0.0, 0.0, 0.0);\n"
    "    float3 lvec = float3(0.0, 0.0, 0.0);\n"
    "    float atten = 0.0;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dr.xyz);\n"
    "        lvec = (ll > 1e-8) ? (dr.xyz / ll) : float3(0.0, 0.0, 0.0);\n"
    "        atten = 1.0;\n"
    "    } else {\n"
    "        float3 to_l = pk.xyz - wpos;\n"
    "        float dist = length(to_l);\n"
    "        if (dist <= 0.0001) return float3(0.0, 0.0, 0.0);\n"
    "        lvec = to_l / dist;\n"
    "        float norm = (dr.w > 0.001) ? saturate(1.0 - dist / dr.w) : 1.0;\n"
    "        float d_att = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dr.xyz);\n"
    "            float3 axis = (al > 1e-8) ? (dr.xyz / al) : float3(0.0, 0.0, 0.0);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cp.x - cp.y, 0.0001);\n"
    "            atten = d_att * saturate((ct - cp.y) / span);\n"
    "        } else {\n"
    "            atten = d_att;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0) return float3(0.0, 0.0, 0.0);\n"
    "    float ndl = max(dot(nn, lvec), 0.0);\n"
    "    float spec = 0.0;\n"
    "    if (ndl > 0.0 && mat_spec > 0.0) {\n"
    "        float3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        float3 hn = (hl > 1e-8) ? (hv / hl) : float3(0.0, 0.0, 0.0);\n"
    "        float ndh = max(dot(nn, hn), 0.0);\n"
    "        if (ndh > 0.0) spec = pow(ndh, shininess) * mat_spec;\n"
    "    }\n"
    "    return (base_rgb * diff_factor * ndl + spec_tint * spec) * ci.xyz * (ci.w * atten);\n"
    "}\n"
    "VSOut vs_main(VSIn v) {\n"
    "    VSOut o;\n"
    "    o.pos = mvp_x * v.pos.x + mvp_y * v.pos.y + mvp_z * v.pos.z + mvp_w;\n"
    "    o.uv = v.uv;\n"
    "    o.wpos = v.pos;\n"
    "    float3 base_rgb = v.col.rgb * mat_albedo.rgb;\n"
    "    float base_a = v.col.a * mat_albedo.a;\n"
    "    float nl = length(v.nrm);\n"
    "    float3 nn = (nl > 1e-8) ? (v.nrm / nl) : float3(0.0, 0.0, 0.0);\n"
    "    o.wnrm = nn;\n"
    "    float3 vd = camera_pos.xyz - v.pos;\n"
    "    float vl = length(vd);\n"
    "    float3 vdir = (vl > 1e-8) ? (vd / vl) : float3(0.0, 0.0, 0.0);\n"
    "    float metal = saturate(mat_pbr.x);\n"
    "    float sm = saturate(1.0 - mat_pbr.y);\n"
    "    float shininess = 4.0 + 124.0 * sm * sm;\n"
    "    float diff_factor = 1.0 - 0.5 * metal;\n"
    "    float3 spec_tint = float3(1.0, 1.0, 1.0) + (base_rgb - float3(1.0, 1.0, 1.0)) * metal;\n"
    "    int vs_pbr_flags = (int)(camera_pos.w + 0.5);\n"
    "    if (vs_pbr_flags != 0 || ext_is_active()) {\n"
    "        o.other = float3(0.0, 0.0, 0.0);\n"
    "        o.dir0 = float3(0.0, 0.0, 0.0);\n"
    "    } else {\n"
    "        float3 other = base_rgb * (ambient.rgb * ambient.w);\n"
    "        float3 dir0 = eval_light(v.pos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, mat_pbr.z, l0_pk, l0_dr, l0_ci, l0_cp);\n"
    "        other += eval_light(v.pos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, mat_pbr.z, l1_pk, l1_dr, l1_ci, l1_cp);\n"
    "        other += eval_light(v.pos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, mat_pbr.z, l2_pk, l2_dr, l2_ci, l2_cp);\n"
    "        other += eval_light(v.pos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, mat_pbr.z, l3_pk, l3_dr, l3_ci, l3_cp);\n"
    "        other += mat_emissive.rgb * mat_pbr.w;\n"
    "        if (shadow_params.x < 0.5) {\n"
    "            float3 sum = other + dir0;\n"
    "            float v_max = (l3_cp.w > 0.5) ? 65504.0 : 1.0;\n"
    "            o.other = (sky_zenith.w > 0.5 && sky_horizon.w > 0.0) ? sum : clamp(sum, 0.0, v_max);\n"
    "            o.dir0 = float3(0.0, 0.0, 0.0);\n"
    "        } else {\n"
    "            o.other = other;\n"
    "            o.dir0 = dir0;\n"
    "        }\n"
    "    }\n"
    "    o.base_rgb = base_rgb;\n"
    "    o.alpha = saturate(base_a);\n"
    "    return o;\n"
    "}\n";

static const char *const kFletchHlsl3DInst =
    "cbuffer U3D : register(b0) {\n"
    "    float4 mvp_x; float4 mvp_y; float4 mvp_z; float4 mvp_w;\n"
    "    float4 camera_pos;\n"
    "    float4 ambient;\n"
    "    float4 mat_albedo;\n"
    "    float4 mat_pbr;\n"
    "    float4 mat_emissive;\n"
    "    float4 l0_pk; float4 l0_dr; float4 l0_ci; float4 l0_cp;\n"
    "    float4 l1_pk; float4 l1_dr; float4 l1_ci; float4 l1_cp;\n"
    "    float4 l2_pk; float4 l2_dr; float4 l2_ci; float4 l2_cp;\n"
    "    float4 l3_pk; float4 l3_dr; float4 l3_ci; float4 l3_cp;\n"
    "};\n"
    "cbuffer CBEnv : register(b1) {\n"
    "    float4 lvp_x; float4 lvp_y; float4 lvp_z; float4 lvp_w;\n"
    "    float4 shadow_params; float4 sky_zenith; float4 sky_horizon; float4 sky_ground; float4 sun_dir_ibl;\n"
    "};\n"
    "cbuffer CBExt3D : register(b2) {\n"
    "    float4 ext_pbr;\n"
    "    float4 ext_sss;\n"
    "    float4 ext_fog_color_mode;\n"
    "    float4 ext_fog_params;\n"
    "    float4 ext_fog_height;\n"
    "    float4 ext_lvp1_x; float4 ext_lvp1_y; float4 ext_lvp1_z; float4 ext_lvp1_w;\n"
    "    float4 ext_csm_params;\n"
    "    float4 ext_extra_meta;\n"
    "    float4 ext_extra_lights[48];\n"
    "};\n"
    "bool ext_is_active() {\n"
    "    return ext_pbr.x > 0.5 || ext_pbr.y > 0.0 || ext_pbr.w > 0.0 ||\n"
    "           ext_fog_color_mode.w > 0.5 || ext_extra_meta.x > 0.5 ||\n"
    "           ext_csm_params.x > 0.5 || ext_csm_params.z > 0.0;\n"
    "}\n"
    "struct Inst { float4 mx; float4 my; float4 mz; float4 mw; float4 tint; };\n"
    "StructuredBuffer<Inst> g_insts : register(t2);\n"
    "struct VSIn {\n"
    "    float3 pos : POSITION;\n"
    "    float3 nrm : NORMAL;\n"
    "    float2 uv  : TEXCOORD0;\n"
    "    float4 col : COLOR0;\n"
    "    uint iid   : SV_InstanceID;\n"
    "};\n"
    "struct VSOut {\n"
    "    float4 pos   : SV_POSITION;\n"
    "    float2 uv    : TEXCOORD0;\n"
    "    float3 other : TEXCOORD1;\n"
    "    float3 dir0  : TEXCOORD2;\n"
    "    float3 wpos  : TEXCOORD3;\n"
    "    float3 wnrm  : TEXCOORD4;\n"
    "    float3 base_rgb : TEXCOORD5;\n"
    "    float  alpha : TEXCOORD6;\n"
    "};\n"
    "float3 eval_light(float3 wpos, float3 nn, float3 vdir, float3 base_rgb, float diff_factor, float3 spec_tint, float shininess, float mat_spec, float4 pk, float4 dr, float4 ci, float4 cp) {\n"
    "    int kind = (int)(pk.w + 0.5);\n"
    "    if (kind == 0) return float3(0.0, 0.0, 0.0);\n"
    "    float3 lvec = float3(0.0, 0.0, 0.0);\n"
    "    float atten = 0.0;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dr.xyz);\n"
    "        lvec = (ll > 1e-8) ? (dr.xyz / ll) : float3(0.0, 0.0, 0.0);\n"
    "        atten = 1.0;\n"
    "    } else {\n"
    "        float3 to_l = pk.xyz - wpos;\n"
    "        float dist = length(to_l);\n"
    "        if (dist <= 0.0001) return float3(0.0, 0.0, 0.0);\n"
    "        lvec = to_l / dist;\n"
    "        float norm = (dr.w > 0.001) ? saturate(1.0 - dist / dr.w) : 1.0;\n"
    "        float d_att = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dr.xyz);\n"
    "            float3 axis = (al > 1e-8) ? (dr.xyz / al) : float3(0.0, 0.0, 0.0);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cp.x - cp.y, 0.0001);\n"
    "            atten = d_att * saturate((ct - cp.y) / span);\n"
    "        } else {\n"
    "            atten = d_att;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0) return float3(0.0, 0.0, 0.0);\n"
    "    float ndl = max(dot(nn, lvec), 0.0);\n"
    "    float spec = 0.0;\n"
    "    if (ndl > 0.0 && mat_spec > 0.0) {\n"
    "        float3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        float3 hn = (hl > 1e-8) ? (hv / hl) : float3(0.0, 0.0, 0.0);\n"
    "        float ndh = max(dot(nn, hn), 0.0);\n"
    "        if (ndh > 0.0) spec = pow(ndh, shininess) * mat_spec;\n"
    "    }\n"
    "    return (base_rgb * diff_factor * ndl + spec_tint * spec) * ci.xyz * (ci.w * atten);\n"
    "}\n"
    "VSOut vs_main(VSIn v) {\n"
    "    Inst ins = g_insts[v.iid];\n"
    "    float3 wpos = (ins.mx * v.pos.x + ins.my * v.pos.y + ins.mz * v.pos.z + ins.mw).xyz;\n"
    "    float3 wn = (ins.mx * v.nrm.x + ins.my * v.nrm.y + ins.mz * v.nrm.z).xyz;\n"
    "    VSOut o;\n"
    "    o.pos = mvp_x * wpos.x + mvp_y * wpos.y + mvp_z * wpos.z + mvp_w;\n"
    "    o.uv = v.uv;\n"
    "    o.wpos = wpos;\n"
    "    float4 vcol = v.col * ins.tint;\n"
    "    float3 base_rgb = vcol.rgb * mat_albedo.rgb;\n"
    "    float base_a = vcol.a * mat_albedo.a;\n"
    "    float nl = length(wn);\n"
    "    float3 nn = (nl > 1e-8) ? (wn / nl) : float3(0.0, 0.0, 0.0);\n"
    "    o.wnrm = nn;\n"
    "    float3 vd = camera_pos.xyz - wpos;\n"
    "    float vl = length(vd);\n"
    "    float3 vdir = (vl > 1e-8) ? (vd / vl) : float3(0.0, 0.0, 0.0);\n"
    "    float metal = saturate(mat_pbr.x);\n"
    "    float sm = saturate(1.0 - mat_pbr.y);\n"
    "    float shininess = 4.0 + 124.0 * sm * sm;\n"
    "    float diff_factor = 1.0 - 0.5 * metal;\n"
    "    float3 spec_tint = float3(1.0, 1.0, 1.0) + (base_rgb - float3(1.0, 1.0, 1.0)) * metal;\n"
    "    int vs_pbr_flags = (int)(camera_pos.w + 0.5);\n"
    "    if (vs_pbr_flags != 0 || ext_is_active()) {\n"
    "        o.other = float3(0.0, 0.0, 0.0);\n"
    "        o.dir0 = float3(0.0, 0.0, 0.0);\n"
    "    } else {\n"
    "        float3 other = base_rgb * (ambient.rgb * ambient.w);\n"
    "        float3 dir0 = eval_light(wpos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, mat_pbr.z, l0_pk, l0_dr, l0_ci, l0_cp);\n"
    "        other += eval_light(wpos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, mat_pbr.z, l1_pk, l1_dr, l1_ci, l1_cp);\n"
    "        other += eval_light(wpos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, mat_pbr.z, l2_pk, l2_dr, l2_ci, l2_cp);\n"
    "        other += eval_light(wpos, nn, vdir, base_rgb, diff_factor, spec_tint, shininess, mat_pbr.z, l3_pk, l3_dr, l3_ci, l3_cp);\n"
    "        other += mat_emissive.rgb * mat_pbr.w;\n"
    "        if (shadow_params.x < 0.5) {\n"
    "            float3 sum = other + dir0;\n"
    "            float v_max = (l3_cp.w > 0.5) ? 65504.0 : 1.0;\n"
    "            o.other = (sky_zenith.w > 0.5 && sky_horizon.w > 0.0) ? sum : clamp(sum, 0.0, v_max);\n"
    "            o.dir0 = float3(0.0, 0.0, 0.0);\n"
    "        } else {\n"
    "            o.other = other;\n"
    "            o.dir0 = dir0;\n"
    "        }\n"
    "    }\n"
    "    o.base_rgb = base_rgb;\n"
    "    o.alpha = saturate(base_a);\n"
    "    return o;\n"
    "}\n";

static const char *const kFletchHlslPs3D =
    "cbuffer U3D : register(b0) {\n"
    "    float4 mvp_x; float4 mvp_y; float4 mvp_z; float4 mvp_w;\n"
    "    float4 camera_pos;\n"
    "    float4 ambient;\n"
    "    float4 mat_albedo;\n"
    "    float4 mat_pbr;\n"
    "    float4 mat_emissive;\n"
    "    float4 l0_pk; float4 l0_dr; float4 l0_ci; float4 l0_cp;\n"
    "    float4 l1_pk; float4 l1_dr; float4 l1_ci; float4 l1_cp;\n"
    "    float4 l2_pk; float4 l2_dr; float4 l2_ci; float4 l2_cp;\n"
    "    float4 l3_pk; float4 l3_dr; float4 l3_ci; float4 l3_cp;\n"
    "};\n"
    "cbuffer CBEnv : register(b1) {\n"
    "    float4 lvp_x; float4 lvp_y; float4 lvp_z; float4 lvp_w;\n"
    "    float4 shadow_params; float4 sky_zenith; float4 sky_horizon; float4 sky_ground; float4 sun_dir_ibl;\n"
    "};\n"
    "cbuffer CBExt3D : register(b2) {\n"
    "    float4 ext_pbr;\n"
    "    float4 ext_sss;\n"
    "    float4 ext_fog_color_mode;\n"
    "    float4 ext_fog_params;\n"
    "    float4 ext_fog_height;\n"
    "    float4 ext_lvp1_x; float4 ext_lvp1_y; float4 ext_lvp1_z; float4 ext_lvp1_w;\n"
    "    float4 ext_csm_params;\n"
    "    float4 ext_extra_meta;\n"
    "    float4 ext_extra_lights[48];\n"
    "};\n"
    "bool ext_is_active() {\n"
    "    return ext_pbr.x > 0.5 || ext_pbr.y > 0.0 || ext_pbr.w > 0.0 ||\n"
    "           ext_fog_color_mode.w > 0.5 || ext_extra_meta.x > 0.5 ||\n"
    "           ext_csm_params.x > 0.5 || ext_csm_params.z > 0.0;\n"
    "}\n"
    "Texture2D u_tex : register(t0);\n"
    "Texture2D<float> g_shadow : register(t1);\n"
    "Texture2D g_normal : register(t3);\n"
    "Texture2D g_mr : register(t4);\n"
    "Texture2D g_emissive : register(t5);\n"
    "SamplerState u_smp : register(s0);\n"
    "SamplerState g_sh_smp : register(s1);\n"
    "SamplerState g_norm_smp : register(s2);\n"
    "SamplerState g_mr_smp : register(s3);\n"
    "SamplerState g_em_smp : register(s4);\n"
    "struct PSIn {\n"
    "    float4 pos   : SV_POSITION;\n"
    "    float2 uv    : TEXCOORD0;\n"
    "    float3 other : TEXCOORD1;\n"
    "    float3 dir0  : TEXCOORD2;\n"
    "    float3 wpos  : TEXCOORD3;\n"
    "    float3 wnrm  : TEXCOORD4;\n"
    "    float3 base_rgb : TEXCOORD5;\n"
    "    float  alpha : TEXCOORD6;\n"
    "};\n"
    "float3 eval_light_ps(float3 wpos, float3 nn, float3 vdir, float3 base_rgb, float diff_f, float3 spec_tint, float shininess, float mat_spec, float4 pk, float4 dr, float4 ci, float4 cp) {\n"
    "    int kind = (int)(pk.w + 0.5);\n"
    "    if (kind == 0) return float3(0.0, 0.0, 0.0);\n"
    "    float3 lvec = float3(0.0, 0.0, 0.0);\n"
    "    float atten = 0.0;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dr.xyz);\n"
    "        lvec = (ll > 1e-8) ? (dr.xyz / ll) : float3(0.0, 0.0, 0.0);\n"
    "        atten = 1.0;\n"
    "    } else {\n"
    "        float3 to_l = pk.xyz - wpos;\n"
    "        float dist = length(to_l);\n"
    "        if (dist <= 0.0001) return float3(0.0, 0.0, 0.0);\n"
    "        lvec = to_l / dist;\n"
    "        float norm = (dr.w > 0.001) ? saturate(1.0 - dist / dr.w) : 1.0;\n"
    "        float d_att = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dr.xyz);\n"
    "            float3 axis = (al > 1e-8) ? (dr.xyz / al) : float3(0.0, 0.0, 0.0);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cp.x - cp.y, 0.0001);\n"
    "            atten = d_att * saturate((ct - cp.y) / span);\n"
    "        } else {\n"
    "            atten = d_att;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0) return float3(0.0, 0.0, 0.0);\n"
    "    float ndl = max(dot(nn, lvec), 0.0);\n"
    "    float spec = 0.0;\n"
    "    if (ndl > 0.0 && mat_spec > 0.0) {\n"
    "        float3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        float3 hn = (hl > 1e-8) ? (hv / hl) : float3(0.0, 0.0, 0.0);\n"
    "        float ndh = max(dot(nn, hn), 0.0);\n"
    "        if (ndh > 0.0) spec = pow(ndh, shininess) * mat_spec;\n"
    "    }\n"
    "    return (base_rgb * diff_f * ndl + spec_tint * spec) * ci.xyz * (ci.w * atten);\n"
    "}\n"
    "float3 eval_sky(float3 dir, float max_rgb) {\n"
    "    float dl = length(dir);\n"
    "    float3 d = (dl > 1e-8) ? (dir / dl) : float3(0.0, 0.0, 0.0);\n"
    "    float up = saturate(d.y);\n"
    "    float dn = saturate(-d.y);\n"
    "    float mid = 1.0 - up - dn;\n"
    "    float3 col = sky_horizon.xyz * mid + sky_zenith.xyz * up + sky_ground.xyz * dn;\n"
    "    float sg = sun_dir_ibl.w;\n"
    "    if (sg > 0.0) {\n"
    "        float sl = length(sun_dir_ibl.xyz);\n"
    "        float3 sdv = (sl > 1e-8) ? (sun_dir_ibl.xyz / sl) : float3(0.0, 1.0, 0.0);\n"
    "        float sd = max(dot(d, sdv), 0.0);\n"
    "        float g2 = sd * sd; float g8 = g2 * g2 * g2 * g2; float g32 = g8 * g8 * g8 * g8;\n"
    "        col += float3(1.0, 0.96, 0.85) * (g32 * sg);\n"
    "    }\n"
    "    return clamp(col, 0.0, max_rgb);\n"
    "}\n"
    "float ggx_ndf(float ndh, float a2) {\n"
    "    float d = ndh * ndh * (a2 - 1.0) + 1.0;\n"
    "    return a2 / max(3.14159265 * d * d, 1e-6);\n"
    "}\n"
    "float smith_ggx(float ndv, float ndl, float k) {\n"
    "    return (ndv / max(ndv * (1.0 - k) + k, 1e-6)) * (ndl / max(ndl * (1.0 - k) + k, 1e-6));\n"
    "}\n"
    "float3 eval_ggx_light_ps(float3 wpos, float3 nn, float3 vdir, float3 base_rgb, float metal, float rough, float4 pk, float4 dr, float4 ci, float4 cp) {\n"
    "    int kind = (int)(pk.w + 0.5);\n"
    "    if (kind == 0) return float3(0.0, 0.0, 0.0);\n"
    "    float3 lvec = float3(0.0, 0.0, 0.0);\n"
    "    float atten = 0.0;\n"
    "    if (kind == 1) {\n"
    "        float ll = length(dr.xyz);\n"
    "        lvec = (ll > 1e-8) ? (dr.xyz / ll) : float3(0.0, 0.0, 0.0);\n"
    "        atten = 1.0;\n"
    "    } else {\n"
    "        float3 to_l = pk.xyz - wpos;\n"
    "        float dist = length(to_l);\n"
    "        if (dist <= 0.0001) return float3(0.0, 0.0, 0.0);\n"
    "        lvec = to_l / dist;\n"
    "        float norm = (dr.w > 0.001) ? saturate(1.0 - dist / dr.w) : 1.0;\n"
    "        float d_att = (norm * norm) / (1.0 + 0.09 * dist + 0.032 * dist * dist);\n"
    "        if (kind == 3) {\n"
    "            float al = length(dr.xyz);\n"
    "            float3 axis = (al > 1e-8) ? (dr.xyz / al) : float3(0.0, 0.0, 0.0);\n"
    "            float ct = dot(-lvec, axis);\n"
    "            float span = max(cp.x - cp.y, 0.0001);\n"
    "            atten = d_att * saturate((ct - cp.y) / span);\n"
    "        } else {\n"
    "            atten = d_att;\n"
    "        }\n"
    "    }\n"
    "    if (atten <= 0.0) return float3(0.0, 0.0, 0.0);\n"
    "    float ndl = max(dot(nn, lvec), 0.0);\n"
    "    float ndv = max(dot(nn, vdir), 0.001);\n"
    "    float r = clamp(rough, 0.04, 1.0);\n"
    "    float alpha = r * r;\n"
    "    float a2 = alpha * alpha;\n"
    "    float k = ((r + 1.0) * (r + 1.0)) * 0.125;\n"
    "    float spec_scale = clamp(ext_extra_meta.y, 0.0, 2.0);\n"
    "    float3 f0 = lerp(float3(0.04 * spec_scale, 0.04 * spec_scale, 0.04 * spec_scale), base_rgb, metal);\n"
    "    float3 diff = float3(0.0, 0.0, 0.0);\n"
    "    float3 spec = float3(0.0, 0.0, 0.0);\n"
    "    if (ndl > 0.0) {\n"
    "        float3 hv = lvec + vdir;\n"
    "        float hl = length(hv);\n"
    "        float3 hn = (hl > 1e-8) ? (hv / hl) : nn;\n"
    "        float ndh = max(dot(nn, hn), 0.0);\n"
    "        float vdh = max(dot(vdir, hn), 0.0);\n"
    "        float om = 1.0 - vdh;\n"
    "        float om2 = om * om;\n"
    "        float sch = om2 * om2 * om;\n"
    "        float3 f = f0 + (float3(1.0, 1.0, 1.0) - f0) * sch;\n"
    "        float3 kd = (float3(1.0, 1.0, 1.0) - f) * (1.0 - metal);\n"
    "        diff = kd * base_rgb * ndl;\n"
    "        float denom = max(4.0 * ndv * ndl, 1e-4);\n"
    "        float d = ggx_ndf(ndh, a2);\n"
    "        float g = smith_ggx(ndv, ndl, k);\n"
    "        spec = f * ((d * g) / denom) * ndl;\n"
    "        if (ext_pbr.y > 0.0) {\n"
    "            float cr = clamp(ext_pbr.z, 0.04, 1.0);\n"
    "            float ca2 = (cr * cr) * (cr * cr);\n"
    "            float ck = ((cr + 1.0) * (cr + 1.0)) * 0.125;\n"
    "            float cf = (0.04 + 0.96 * sch) * clamp(ext_pbr.y, 0.0, 1.0);\n"
    "            float cd = ggx_ndf(ndh, ca2);\n"
    "            float cg = smith_ggx(ndv, ndl, ck);\n"
    "            float cs = ((cd * cg) / denom) * cf * ndl;\n"
    "            spec = spec * (1.0 - cf * 0.5) + float3(cs, cs, cs);\n"
    "        }\n"
    "    }\n"
    "    float3 sss = float3(0.0, 0.0, 0.0);\n"
    "    if (ext_pbr.w > 0.0) {\n"
    "        float wrap = saturate(ext_sss.w);\n"
    "        float wndl = saturate((dot(nn, lvec) + wrap) / (1.0 + wrap));\n"
    "        float back = max(dot(vdir, -lvec), 0.0);\n"
    "        float sa = (wndl * 0.5 + back * back * 0.5) * clamp(ext_pbr.w, 0.0, 2.0) * (1.0 - metal);\n"
    "        float3 sx = saturate(ext_sss.xyz);\n"
    "        float3 s_lin = float3(sx.x <= 0.04045 ? sx.x / 12.92 : pow((sx.x + 0.055) / 1.055, 2.4), sx.y <= 0.04045 ? sx.y / 12.92 : pow((sx.y + 0.055) / 1.055, 2.4), sx.z <= 0.04045 ? sx.z / 12.92 : pow((sx.z + 0.055) / 1.055, 2.4));\n"
    "        sss = s_lin * base_rgb * sa;\n"
    "    }\n"
    "    return (diff + spec + sss) * ci.xyz * (ci.w * atten);\n"
    "}\n"
    "float2 vogel(int i, int total, float rot) {\n"
    "    float r = sqrt(((float)i + 0.5) / (float)total);\n"
    "    float th = (float)i * 2.39996323 + rot;\n"
    "    return float2(cos(th) * r, sin(th) * r);\n"
    "}\n"
    "float3 apply_fog_ps(float3 col, float3 wpos, float3 cam_pos, float max_rgb) {\n"
    "    float mode = ext_fog_color_mode.w;\n"
    "    if (mode < 0.5 || ext_fog_height.z <= 0.0) return col;\n"
    "    float dist = length(wpos - cam_pos);\n"
    "    float fd = 0.0;\n"
    "    if (mode < 1.5) {\n"
    "        fd = saturate((dist - ext_fog_params.x) / max(ext_fog_params.y - ext_fog_params.x, 0.0001));\n"
    "    } else if (mode < 2.5) {\n"
    "        fd = saturate(1.0 - exp(-ext_fog_params.z * dist));\n"
    "    } else {\n"
    "        float d = ext_fog_params.z * dist;\n"
    "        fd = saturate(1.0 - exp(-(d * d)));\n"
    "    }\n"
    "    float fh = 0.0;\n"
    "    if (ext_fog_height.y > 0.0 && ext_fog_params.w > 0.0) {\n"
    "        float dy = max(wpos.y - ext_fog_height.x, 0.0);\n"
    "        fh = saturate(exp(-dy * ext_fog_params.w) * ext_fog_height.y * (1.0 - exp(-dist * 0.08)));\n"
    "    }\n"
    "    float ff = clamp(max(fd, fh), 0.0, ext_fog_height.z);\n"
    "    float3 fcol = ext_fog_color_mode.xyz;\n"
    "    if (ext_fog_height.w > 0.0) {\n"
    "        fcol = lerp(fcol, eval_sky(wpos - cam_pos, max_rgb), ext_fog_height.w);\n"
    "    }\n"
    "    return lerp(col, fcol, ff);\n"
    "}\n"
    "float4 ps_main(PSIn i) : SV_TARGET {\n"
    "    float sh = 1.0;\n"
    "    if (shadow_params.x > 0.5) {\n"
    "        bool use_csm = ext_csm_params.x > 0.5;\n"
    "        float cam_dist = length(i.wpos - camera_pos.xyz);\n"
    "        bool use_c1 = use_csm && (cam_dist > ext_csm_params.y);\n"
    "        float4 lc = use_c1\n"
    "            ? (ext_lvp1_x * i.wpos.x + ext_lvp1_y * i.wpos.y + ext_lvp1_z * i.wpos.z + ext_lvp1_w)\n"
    "            : (lvp_x * i.wpos.x + lvp_y * i.wpos.y + lvp_z * i.wpos.z + lvp_w);\n"
    "        if (lc.w > 1e-6) {\n"
    "            float3 ndc = lc.xyz / lc.w;\n"
    "            float ux_loc = ndc.x * 0.5 + 0.5;\n"
    "            float uvy = 0.5 - ndc.y * 0.5;\n"
    "            if (ndc.z >= 0.0 && ndc.z <= 1.0 && ux_loc >= 0.0 && ux_loc <= 1.0 && uvy >= 0.0 && uvy <= 1.0) {\n"
    "                float u_off = use_csm ? (use_c1 ? 0.5 : 0.0) : 0.0;\n"
    "                float u_scale = use_csm ? 0.5 : 1.0;\n"
    "                float inv_sz = shadow_params.w;\n"
    "                float bias = shadow_params.y;\n"
    "                float pcss = ext_csm_params.z;\n"
    "                if (pcss > 0.0) {\n"
    "                    float rot = frac(sin(dot(i.wpos.xz, float2(12.9898, 78.233))) * 43758.5453) * 6.2831853;\n"
    "                    float blk_sum = 0.0;\n"
    "                    float blk_cnt = 0.0;\n"
    "                    for (int bi = 0; bi < 8; bi++) {\n"
    "                        float2 vo = vogel(bi, 8, rot) * (inv_sz * 6.0);\n"
    "                        float su = saturate(ux_loc + vo.x) * u_scale + u_off;\n"
    "                        float sv = saturate(uvy + vo.y);\n"
    "                        float md = g_shadow.SampleLevel(g_sh_smp, float2(su, sv), 0.0);\n"
    "                        if (ndc.z - bias > md) { blk_sum += md; blk_cnt += 1.0; }\n"
    "                    }\n"
    "                    float rad = 1.0;\n"
    "                    if (blk_cnt > 0.0) {\n"
    "                        float avg = blk_sum / blk_cnt;\n"
    "                        rad = clamp(((ndc.z - avg) / max(avg, 0.001)) * pcss * 6.0, 1.0, 8.0);\n"
    "                    }\n"
    "                    float occ = 0.0;\n"
    "                    for (int pi = 0; pi < 16; pi++) {\n"
    "                        float2 vo = vogel(pi, 16, rot + 1.1) * (inv_sz * rad);\n"
    "                        float su = saturate(ux_loc + vo.x) * u_scale + u_off;\n"
    "                        float sv = saturate(uvy + vo.y);\n"
    "                        float md = g_shadow.SampleLevel(g_sh_smp, float2(su, sv), 0.0);\n"
    "                        if (ndc.z - bias > md) occ += 1.0;\n"
    "                    }\n"
    "                    sh = 1.0 - (occ / 16.0) * shadow_params.z;\n"
    "                } else {\n"
    "                    float occ = 0.0;\n"
    "                    for (int dy = -1; dy <= 1; dy++) {\n"
    "                        for (int dx = -1; dx <= 1; dx++) {\n"
    "                            float su = saturate(ux_loc + (float)dx * inv_sz) * u_scale + u_off;\n"
    "                            float sv = saturate(uvy + (float)dy * inv_sz);\n"
    "                            float md = g_shadow.SampleLevel(g_sh_smp, float2(su, sv), 0.0);\n"
    "                            if (ndc.z - bias > md) occ += 1.0;\n"
    "                        }\n"
    "                    }\n"
    "                    sh = 1.0 - (occ / 9.0) * shadow_params.z;\n"
    "                }\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "    float max_rgb = (l3_cp.w > 0.5) ? 65504.0 : 1.0;\n"
    "    int pbr_flags = (int)(camera_pos.w + 0.5);\n"
    "    bool ggx_on = (ext_pbr.x > 0.5 || ext_pbr.y > 0.0 || ext_pbr.w > 0.0);\n"
    "    if (pbr_flags != 0 || ext_is_active()) {\n"
    "        float4 alb = u_tex.Sample(u_smp, i.uv);\n"
    "        float3 bx = saturate(i.base_rgb);\n"
    "        float3 lin_base = ggx_on ? float3(bx.x <= 0.04045 ? bx.x / 12.92 : pow((bx.x + 0.055) / 1.055, 2.4), bx.y <= 0.04045 ? bx.y / 12.92 : pow((bx.y + 0.055) / 1.055, 2.4), bx.z <= 0.04045 ? bx.z / 12.92 : pow((bx.z + 0.055) / 1.055, 2.4)) : i.base_rgb;\n"
    "        float3 base_rgb = lin_base * alb.xyz;\n"
    "        float nl = length(i.wnrm);\n"
    "        float3 nn = (nl > 1e-8) ? (i.wnrm / nl) : float3(0.0, 1.0, 0.0);\n"
    "        if ((pbr_flags & 1) != 0) {\n"
    "            float3 dp1 = ddx(i.wpos);\n"
    "            float3 dp2 = ddy(i.wpos);\n"
    "            float2 duv1 = ddx(i.uv);\n"
    "            float2 duv2 = ddy(i.uv);\n"
    "            float det = duv1.x * duv2.y - duv2.x * duv1.y;\n"
    "            float3 t = float3(0.0, 0.0, 0.0);\n"
    "            float3 b = float3(0.0, 0.0, 0.0);\n"
    "            if (abs(det) > 1e-8) {\n"
    "                float inv_d = 1.0 / det;\n"
    "                float3 tr = (dp1 * duv2.y - dp2 * duv1.y) * inv_d;\n"
    "                float3 br = (dp2 * duv1.x - dp1 * duv2.x) * inv_d;\n"
    "                t = tr - nn * dot(nn, tr);\n"
    "                b = br - nn * dot(nn, br);\n"
    "                float tl = length(t);\n"
    "                float bl = length(b);\n"
    "                t = (tl > 1e-8) ? (t / tl) : float3(0.0, 0.0, 0.0);\n"
    "                b = (bl > 1e-8) ? (b / bl) : float3(0.0, 0.0, 0.0);\n"
    "            }\n"
    "            if (dot(t, t) <= 1e-8 || dot(b, b) <= 1e-8) {\n"
    "                float3 up = (abs(nn.y) < 0.999) ? float3(0.0, 1.0, 0.0) : float3(1.0, 0.0, 0.0);\n"
    "                t = normalize(cross(up, nn));\n"
    "                b = cross(nn, t);\n"
    "            }\n"
    "            float3 nm = g_normal.Sample(g_norm_smp, i.uv).xyz * 2.0 - 1.0;\n"
    "            nm.xy *= mat_emissive.w;\n"
    "            float ml = length(nm);\n"
    "            nm = (ml > 1e-8) ? (nm / ml) : float3(0.0, 0.0, 1.0);\n"
    "            float3 pn = t * nm.x + b * nm.y + nn * nm.z;\n"
    "            float pl = length(pn);\n"
    "            if (pl > 1e-8) nn = pn / pl;\n"
    "        }\n"
    "        float eff_metal = saturate(mat_pbr.x);\n"
    "        float eff_rough = clamp(mat_pbr.y, 0.04, 1.0);\n"
    "        float ao = 1.0;\n"
    "        if ((pbr_flags & 2) != 0) {\n"
    "            float3 mr = g_mr.Sample(g_mr_smp, i.uv).xyz;\n"
    "            if ((pbr_flags & 8) != 0) {\n"
    "                ao = 1.0 + (mr.x - 1.0) * saturate(l3_cp.z);\n"
    "            }\n"
    "            eff_rough = clamp(mat_pbr.y * mr.y, 0.04, 1.0);\n"
    "            eff_metal = saturate(mat_pbr.x * mr.z);\n"
    "        }\n"
    "        float sm = saturate(1.0 - eff_rough);\n"
    "        float shininess = 4.0 + 124.0 * sm * sm;\n"
    "        float diff_f = 1.0 - 0.5 * eff_metal;\n"
    "        float3 spec_tint = float3(1.0, 1.0, 1.0) + (base_rgb - float3(1.0, 1.0, 1.0)) * eff_metal;\n"
    "        float3 vd = camera_pos.xyz - i.wpos;\n"
    "        float vl = length(vd);\n"
    "        float3 vdir = (vl > 1e-8) ? (vd / vl) : float3(0.0, 0.0, 1.0);\n"
    "        float3 lit = base_rgb * (ambient.xyz * ambient.w * ao);\n"
    "        if (ggx_on) {\n"
    "            lit += eval_ggx_light_ps(i.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, l0_pk, l0_dr, l0_ci, l0_cp) * sh;\n"
    "            lit += eval_ggx_light_ps(i.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, l1_pk, l1_dr, l1_ci, l1_cp);\n"
    "            lit += eval_ggx_light_ps(i.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, l2_pk, l2_dr, l2_ci, l2_cp);\n"
    "            lit += eval_ggx_light_ps(i.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, l3_pk, l3_dr, l3_ci, l3_cp);\n"
    "        } else {\n"
    "            lit += eval_light_ps(i.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, mat_pbr.z, l0_pk, l0_dr, l0_ci, l0_cp) * sh;\n"
    "            lit += eval_light_ps(i.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, mat_pbr.z, l1_pk, l1_dr, l1_ci, l1_cp);\n"
    "            lit += eval_light_ps(i.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, mat_pbr.z, l2_pk, l2_dr, l2_ci, l2_cp);\n"
    "            lit += eval_light_ps(i.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, mat_pbr.z, l3_pk, l3_dr, l3_ci, l3_cp);\n"
    "        }\n"
    "        int extra_n = (int)(ext_extra_meta.x + 0.5);\n"
    "        for (int ei = 0; ei < 12; ei++) {\n"
    "            if (ei >= extra_n) break;\n"
    "            float4 epk = ext_extra_lights[ei * 4];\n"
    "            float4 edr = ext_extra_lights[ei * 4 + 1];\n"
    "            float4 eci = ext_extra_lights[ei * 4 + 2];\n"
    "            float4 ecp = ext_extra_lights[ei * 4 + 3];\n"
    "            if (ggx_on) {\n"
    "                lit += eval_ggx_light_ps(i.wpos, nn, vdir, base_rgb, eff_metal, eff_rough, epk, edr, eci, ecp);\n"
    "            } else {\n"
    "                lit += eval_light_ps(i.wpos, nn, vdir, base_rgb, diff_f, spec_tint, shininess, mat_pbr.z, epk, edr, eci, ecp);\n"
    "            }\n"
    "        }\n"
    "        if (sky_zenith.w > 0.5 && sky_horizon.w > 0.0) {\n"
    "            float3 hemi = eval_sky(nn, max_rgb);\n"
    "            float3 refl = nn * (2.0 * dot(nn, vdir)) - vdir;\n"
    "            float3 env_s = eval_sky(refl, max_rgb);\n"
    "            float cc_boost = (ext_pbr.y > 0.0) ? (ext_pbr.y * (1.0 - ext_pbr.z) * 0.5) : 0.0;\n"
    "            float sw = (0.25 + 0.75 * eff_metal) * sm + cc_boost;\n"
    "            lit += (base_rgb * hemi * 0.5 * ao + env_s * sw) * sky_horizon.w;\n"
    "        }\n"
    "        float3 ex = saturate(mat_emissive.xyz);\n"
    "        float3 lin_em = ggx_on ? float3(ex.x <= 0.04045 ? ex.x / 12.92 : pow((ex.x + 0.055) / 1.055, 2.4), ex.y <= 0.04045 ? ex.y / 12.92 : pow((ex.y + 0.055) / 1.055, 2.4), ex.z <= 0.04045 ? ex.z / 12.92 : pow((ex.z + 0.055) / 1.055, 2.4)) : mat_emissive.xyz;\n"
    "        float3 em = lin_em * mat_pbr.w;\n"
    "        if ((pbr_flags & 4) != 0) {\n"
    "            em *= g_emissive.Sample(g_em_smp, i.uv).xyz;\n"
    "        }\n"
    "        lit += em;\n"
    "        lit = apply_fog_ps(lit, i.wpos, camera_pos.xyz, max_rgb);\n"
    "        float4 out_pbr = float4(clamp(lit, 0.0, max_rgb), saturate(i.alpha * alb.w));\n"
    "        clip(out_pbr.a - 0.0001);\n"
    "        return out_pbr;\n"
    "    }\n"
    "    float3 lit = i.other + i.dir0 * sh;\n"
    "    if (sky_zenith.w > 0.5 && sky_horizon.w > 0.0) {\n"
    "        float nl = length(i.wnrm);\n"
    "        float3 wn = (nl > 1e-8) ? (i.wnrm / nl) : float3(0.0, 1.0, 0.0);\n"
    "        float3 hemi = eval_sky(wn, max_rgb);\n"
    "        float3 vd = camera_pos.xyz - i.wpos;\n"
    "        float vl = length(vd);\n"
    "        float3 vdir = (vl > 1e-8) ? (vd / vl) : float3(0.0, 0.0, 1.0);\n"
    "        float3 refl = wn * (2.0 * dot(wn, vdir)) - vdir;\n"
    "        float3 env_s = eval_sky(refl, max_rgb);\n"
    "        float metal = saturate(mat_pbr.x);\n"
    "        float sm = saturate(1.0 - mat_pbr.y);\n"
    "        float spec_w = (0.25 + 0.75 * metal) * sm;\n"
    "        lit += (i.base_rgb * hemi * 0.5 + env_s * spec_w) * sky_horizon.w;\n"
    "    }\n"
    "    float4 out_col = u_tex.Sample(u_smp, i.uv) * float4(clamp(lit, 0.0, max_rgb), i.alpha);\n"
    "    clip(out_col.a - 0.0001);\n"
    "    return out_col;\n"
    "}\n";

static const char *const kFletchHlslShadow =
    "cbuffer CBEnv : register(b1) {\n"
    "    float4 lvp_x; float4 lvp_y; float4 lvp_z; float4 lvp_w;\n"
    "    float4 shadow_params; float4 sky_zenith; float4 sky_horizon; float4 sky_ground; float4 sun_dir_ibl;\n"
    "};\n"
    "struct VSIn { float3 pos : POSITION; float3 nrm : NORMAL; float2 uv : TEXCOORD0; float4 col : COLOR0; };\n"
    "float4 vs_main(VSIn v) : SV_POSITION {\n"
    "    return lvp_x * v.pos.x + lvp_y * v.pos.y + lvp_z * v.pos.z + lvp_w;\n"
    "}\n";

static const char *const kFletchHlslShadowInst =
    "cbuffer CBEnv : register(b1) {\n"
    "    float4 lvp_x; float4 lvp_y; float4 lvp_z; float4 lvp_w;\n"
    "    float4 shadow_params; float4 sky_zenith; float4 sky_horizon; float4 sky_ground; float4 sun_dir_ibl;\n"
    "};\n"
    "struct Inst { float4 mx; float4 my; float4 mz; float4 mw; float4 tint; };\n"
    "StructuredBuffer<Inst> g_insts : register(t2);\n"
    "struct VSIn { float3 pos : POSITION; float3 nrm : NORMAL; float2 uv : TEXCOORD0; float4 col : COLOR0; uint iid : SV_InstanceID; };\n"
    "float4 vs_main(VSIn v) : SV_POSITION {\n"
    "    Inst ins = g_insts[v.iid];\n"
    "    float3 wpos = (ins.mx * v.pos.x + ins.my * v.pos.y + ins.mz * v.pos.z + ins.mw).xyz;\n"
    "    return lvp_x * wpos.x + lvp_y * wpos.y + lvp_z * wpos.z + lvp_w;\n"
    "}\n";

static const char *const kFletchHlslSkyboxVs =
    "struct VSOut { float4 pos : SV_POSITION; float2 ndc : TEXCOORD0; };\n"
    "VSOut vs_main(uint vid : SV_VertexID) {\n"
    "    float x = (vid == 1u) ? 3.0 : -1.0;\n"
    "    float y = (vid == 2u) ? 3.0 : -1.0;\n"
    "    VSOut o; o.pos = float4(x, y, 1.0, 1.0); o.ndc = float2(x, y); return o;\n"
    "}\n";

static const char *const kFletchHlslSkyboxPs =
    "cbuffer CBEnv : register(b1) {\n"
    "    float4 lvp_x; float4 lvp_y; float4 lvp_z; float4 lvp_w;\n"
    "    float4 shadow_params; float4 sky_zenith; float4 sky_horizon; float4 sky_ground; float4 sun_dir_ibl;\n"
    "};\n"
    "cbuffer CBSky : register(b2) {\n"
    "    float4 ivp_x; float4 ivp_y; float4 ivp_z; float4 ivp_w; float4 cam_pos;\n"
    "};\n"
    "struct PSIn { float4 pos : SV_POSITION; float2 ndc : TEXCOORD0; };\n"
    "float4 ps_main(PSIn i) : SV_TARGET {\n"
    "    float4 fh = ivp_x * i.ndc.x + ivp_y * i.ndc.y + ivp_z + ivp_w;\n"
    "    float3 fp = (abs(fh.w) > 1e-6) ? (fh.xyz / fh.w) : float3(0.0, 1.0, 0.0);\n"
    "    float3 dir = fp - cam_pos.xyz;\n"
    "    float dl = length(dir);\n"
    "    float3 d = (dl > 1e-8) ? (dir / dl) : float3(0.0, 0.0, 0.0);\n"
    "    float up = saturate(d.y); float dn = saturate(-d.y); float mid = 1.0 - up - dn;\n"
    "    float3 col = sky_horizon.xyz * mid + sky_zenith.xyz * up + sky_ground.xyz * dn;\n"
    "    float sg = sun_dir_ibl.w;\n"
    "    if (sg > 0.0) {\n"
    "        float sl = length(sun_dir_ibl.xyz);\n"
    "        float3 sdv = (sl > 1e-8) ? (sun_dir_ibl.xyz / sl) : float3(0.0, 1.0, 0.0);\n"
    "        float sd = max(dot(d, sdv), 0.0);\n"
    "        float g2 = sd * sd; float g8 = g2 * g2 * g2 * g2; float g32 = g8 * g8 * g8 * g8;\n"
    "        col += float3(1.0, 0.96, 0.85) * (g32 * sg);\n"
    "    }\n"
    "    float sky_max = (cam_pos.w > 1.5) ? 65504.0 : 1.0;\n"
    "    return float4(clamp(col, 0.0, sky_max), 1.0);\n"
    "}\n";

static const char *const kFletchHlslDepthResPs =
    "Texture2DMS<float> g_msaa_depth : register(t0);\n"
    "struct PSIn { float4 pos : SV_POSITION; float2 ndc : TEXCOORD0; };\n"
    "float ps_main(PSIn i) : SV_Depth {\n"
    "    return g_msaa_depth.Load(int2(i.pos.xy), 0);\n"
    "}\n";

static const char *const kFletchHlslPs =
    "Texture2D u_tex : register(t0);\n"
    "SamplerState u_smp : register(s0);\n"
    "struct PSIn {\n"
    "    float4 pos : SV_POSITION;\n"
    "    float2 uv  : TEXCOORD0;\n"
    "    float4 col : COLOR0;\n"
    "};\n"
    "float4 ps_main(PSIn i) : SV_TARGET {\n"
    "    return u_tex.Sample(u_smp, i.uv) * i.col;\n"
    "}\n";

typedef struct FletchWinTexSlot {
    ID3D11Texture2D *tex;
    ID3D11ShaderResourceView *srv;
    uint32_t width;
    uint32_t height;
    uint32_t gen;
    uint32_t alive;
    uint8_t filter;
    uint8_t wrap;
    uint8_t aniso;
    uint8_t is_srgb;
    uint8_t rt_owned;
    uint8_t mip_levels;
    uint8_t is_depth;
    uint8_t is_compressed;
} FletchWinTexSlot;

typedef struct FletchWinRtSlot {
    ID3D11RenderTargetView *rtv;
    ID3D11Texture2D *depth_tex;
    ID3D11DepthStencilView *dsv;
    ID3D11Texture2D *msaa_color_tex;
    ID3D11RenderTargetView *msaa_rtv;
    ID3D11Texture2D *msaa_depth_tex;
    ID3D11DepthStencilView *msaa_dsv;
    ID3D11ShaderResourceView *msaa_depth_srv;
    uint32_t msaa_samples;
    uint32_t tex_slot;
    uint32_t tex_gen;
    uint32_t depth_tex_slot;
    uint32_t depth_tex_gen;
    uint8_t hdr;
    uint8_t pad_rt[3];
    uint32_t width;
    uint32_t height;
    uint32_t gen;
    uint32_t alive;
} FletchWinRtSlot;

typedef struct FletchWinShaderSlot {
    ID3D11VertexShader *vs;
    ID3D11PixelShader *ps;
    uint32_t gen;
    uint32_t alive;
} FletchWinShaderSlot;

typedef struct FletchWinShader3DSlot {
    ID3D11VertexShader *vs;
    ID3D11VertexShader *vs_inst;
    ID3D11VertexShader *vs_shadow;
    ID3D11VertexShader *vs_shadow_inst;
    ID3D11PixelShader *ps;
    uint32_t gen;
    uint32_t alive;
} FletchWinShader3DSlot;

typedef struct FletchWinMeshSlot {
    ID3D11Buffer *vb;
    ID3D11Buffer *ib;
    size_t vb_cap;
    size_t ib_cap;
    uint32_t vert_count;
    uint32_t index_count;
    uint32_t gen;
    uint32_t alive;
} FletchWinMeshSlot;

typedef struct FletchWinCtx {
    HWND hwnd;
    int32_t offscreen;
    int32_t d3d_ready;
    int32_t is_warp;
    int32_t fullscreen;
    RECT saved_rect;
    DWORD saved_style;
    HCURSOR current_cursor;
    uint32_t cursor_id;
    int32_t cursor_hidden;
    int32_t cursor_locked;
    uint32_t mouse_buttons_down;
    float backing_scale;
    uint32_t width;
    uint32_t height;
    uint32_t blend_mode;
    uint32_t depth_test_3d;
    uint32_t depth_write_3d;
    uint32_t cull_mode_3d;
    int32_t scissor_enabled;
    int32_t scissor_x;
    int32_t scissor_y;
    int32_t scissor_w;
    int32_t scissor_h;
    uint8_t clear_rgba[4];

    FletchWinEvent events[FLETCH_WIN_EV_CAP];
    uint32_t ev_head;
    uint32_t ev_tail;
    uint32_t ev_count;
    uint16_t pending_high_surrogate;
    char drop_paths[32][1024];
    uint32_t drop_head;
    uint32_t drop_tail;
    uint32_t drop_count;
    char ime_preedit[512];
    uint32_t ime_cursor;

    ID3D11Device *dev;
    ID3D11DeviceContext *ic;
    IDXGISwapChain *swap;
    ID3D11Texture2D *color_tex;
    ID3D11RenderTargetView *rtv;
    ID3D11Texture2D *depth_tex;
    ID3D11DepthStencilView *dsv;
    ID3D11Texture2D *staging_tex;
    uint32_t staging_w;
    uint32_t staging_h;

    ID3D11VertexShader *vs2d;
    ID3D11InputLayout *il2d;
    ID3D11VertexShader *vs3d;
    ID3D11VertexShader *vs3d_inst;
    ID3D11VertexShader *vs_shadow;
    ID3D11VertexShader *vs_shadow_inst;
    ID3D11VertexShader *vs_sky;
    ID3D11InputLayout *il3d;
    ID3D11PixelShader *ps;
    ID3D11PixelShader *ps3d;
    ID3D11PixelShader *ps_sky;
    ID3D11PixelShader *ps_depth_res;
    ID3D11Buffer *cb2d;
    ID3D11Buffer *cb3d;
    ID3D11Buffer *cb_env;
    ID3D11Buffer *cb_ext3d;
    ID3D11Buffer *cb_c3d_scene;
    ID3D11Buffer *cb_c3d_params;
    ID3D11Buffer *cb_sky;
    ID3D11Buffer *cb_sh_frame;
    ID3D11Buffer *cb_sh_params;
    ID3D11RasterizerState *rs;
    ID3D11RasterizerState *rs3d[3];
    ID3D11DepthStencilState *ds2d;
    ID3D11DepthStencilState *ds3d;
    ID3D11DepthStencilState *ds3d_states[3][2];
    ID3D11DepthStencilState *ds_sky;
    ID3D11DepthStencilState *ds_depth_res;
    ID3D11BlendState *blend[4];
    ID3D11SamplerState *samplers[30];
    ID3D11SamplerState *shadow_sampler;
    ID3D11Texture2D *white_tex;
    ID3D11ShaderResourceView *white_srv;
    ID3D11Texture2D *dummy_shadow_tex;
    ID3D11ShaderResourceView *dummy_shadow_srv;
    ID3D11Texture2D *shadow_tex;
    ID3D11DepthStencilView *shadow_dsv;
    ID3D11ShaderResourceView *shadow_srv;
    ID3D11Buffer *dyn_vb;
    size_t dyn_vb_cap;
    ID3D11Buffer *dyn_ib;
    size_t dyn_ib_cap;
    ID3D11Buffer *dyn_inst;
    ID3D11ShaderResourceView *dyn_inst_srv;
    size_t dyn_inst_cap;
    uint32_t shadow_size;
    uint32_t shadow_w;
    uint32_t shadow_h;
    int32_t shadow_csm;
    uint32_t shadow_cascade;
    int32_t shadow_active;
    uint64_t rumble_end_ms[4];
    uint8_t rumble_active[4];
    FletchWinEnvShadowUniforms shadow_vp1;
    FletchWinExt3DUniforms ext3d;
    int32_t ext_dirty;
    int32_t msaa4_supported;
    UINT msaa4_quality;
    int32_t msaa4_hdr_supported;
    FletchWinEnvShadowUniforms env3d;
    int32_t env_dirty;
    uint32_t pbr_normal_slot;
    uint32_t pbr_normal_gen;
    uint32_t pbr_mr_slot;
    uint32_t pbr_mr_gen;
    uint32_t pbr_em_slot;
    uint32_t pbr_em_gen;

    FletchWinTexSlot *tex;
    size_t tex_len;
    size_t tex_cap;
    FletchWinMeshSlot *meshes;
    size_t mesh_len;
    size_t mesh_cap;
    uint32_t *mesh_free;
    size_t mesh_free_len;
    size_t mesh_free_cap;
    FletchWinShaderSlot *shaders;
    size_t sh_len;
    size_t sh_cap;
    uint32_t *sh_free;
    size_t sh_free_len;
    size_t sh_free_cap;
    FletchWinShader3DSlot *shaders_3d;
    size_t sh3d_len;
    size_t sh3d_cap;
    uint32_t *sh3d_free;
    size_t sh3d_free_len;
    size_t sh3d_free_cap;
    int32_t c3d_active;
    uint32_t c3d_slot;
    uint32_t c3d_gen;
    uint32_t c3d_aux_slot[8];
    uint32_t c3d_aux_gen[8];
    uint32_t c3d_depth_slot;
    uint32_t c3d_depth_gen;
    FletchWinShader3DScene c3d_scene;
    uint8_t c3d_params[1024];
    uint32_t *tex_free;
    size_t tex_free_len;
    size_t tex_free_cap;

    FletchWinRtSlot *rt;
    size_t rt_len;
    size_t rt_cap;
    uint32_t *rt_free;
    size_t rt_free_len;
    size_t rt_free_cap;
    int32_t rt_stack[4];
    int32_t rt_depth;
} FletchWinCtx;

typedef struct FletchWinAudio {
    SRWLOCK mu;
    float *ring;
    uint32_t cap_frames;
    uint32_t read_pos;
    uint32_t write_pos;
    uint32_t count_frames;
    uint32_t hw_pad_frames;
    uint32_t sample_rate;
    int32_t headless;
    volatile LONG audio_live;
    volatile LONG stop_req;
    int32_t had_live;
    HANDLE worker;
    HANDLE init_ev;
    HANDLE stop_ev;
} FletchWinAudio;

static void win_push_event(FletchWinCtx *c, uint32_t kind, uint32_t code, float a, float b) {
    if (c == NULL || c->ev_count >= FLETCH_WIN_EV_CAP) return;
    FletchWinEvent ev;
    ev.kind = kind;
    ev.code = code;
    ev.a = a;
    ev.b = b;
    c->events[c->ev_tail] = ev;
    c->ev_tail = (c->ev_tail + 1u) % FLETCH_WIN_EV_CAP;
    c->ev_count += 1u;
}

#ifndef DXGI_ERROR_DEVICE_REMOVED
#define DXGI_ERROR_DEVICE_REMOVED ((HRESULT)0x887A0005L)
#endif
#ifndef DXGI_ERROR_DEVICE_HUNG
#define DXGI_ERROR_DEVICE_HUNG ((HRESULT)0x887A0006L)
#endif
#ifndef DXGI_ERROR_DEVICE_RESET
#define DXGI_ERROR_DEVICE_RESET ((HRESULT)0x887A0007L)
#endif
#ifndef DXGI_ERROR_DRIVER_INTERNAL_ERROR
#define DXGI_ERROR_DRIVER_INTERNAL_ERROR ((HRESULT)0x887A0020L)
#endif

static int win_hr_device_lost(HRESULT hr) {
    return hr == DXGI_ERROR_DEVICE_REMOVED ||
           hr == DXGI_ERROR_DEVICE_RESET ||
           hr == DXGI_ERROR_DEVICE_HUNG ||
           hr == DXGI_ERROR_DRIVER_INTERNAL_ERROR;
}

static int win_check_hr(FletchWinCtx *c, HRESULT hr) {
    if (win_hr_device_lost(hr)) {
        c->d3d_ready = 0;
    }
    return SUCCEEDED(hr);
}

static void win_release_targets(FletchWinCtx *c) {
    if (c->dsv != NULL) { ID3D11DepthStencilView_Release(c->dsv); c->dsv = NULL; }
    if (c->depth_tex != NULL) { ID3D11Texture2D_Release(c->depth_tex); c->depth_tex = NULL; }
    if (c->rtv != NULL) { ID3D11RenderTargetView_Release(c->rtv); c->rtv = NULL; }
    if (c->color_tex != NULL) { ID3D11Texture2D_Release(c->color_tex); c->color_tex = NULL; }
}

static int win_create_depth_pair(FletchWinCtx *c, uint32_t w, uint32_t h, ID3D11Texture2D **out_tex, ID3D11DepthStencilView **out_dsv) {
    D3D11_TEXTURE2D_DESC dd;
    memset(&dd, 0, sizeof(dd));
    dd.Width = w;
    dd.Height = h;
    dd.MipLevels = 1u;
    dd.ArraySize = 1u;
    dd.Format = DXGI_FORMAT_D32_FLOAT;
    dd.SampleDesc.Count = 1u;
    dd.Usage = D3D11_USAGE_DEFAULT;
    dd.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &dd, NULL, out_tex))) return 0;
    if (!win_check_hr(c, ID3D11Device_CreateDepthStencilView(c->dev, (ID3D11Resource *)(*out_tex), NULL, out_dsv))) {
        ID3D11Texture2D_Release(*out_tex);
        *out_tex = NULL;
        return 0;
    }
    return 1;
}

static int win_create_main_targets(FletchWinCtx *c, uint32_t w, uint32_t h) {
    win_release_targets(c);
    if (c->swap != NULL) {
        if (!win_check_hr(c, IDXGISwapChain_GetBuffer(c->swap, 0u, &kFletchIidID3D11Texture2D, (void **)&c->color_tex))) {
            return 0;
        }
    } else {
        D3D11_TEXTURE2D_DESC cd;
        memset(&cd, 0, sizeof(cd));
        cd.Width = w;
        cd.Height = h;
        cd.MipLevels = 1u;
        cd.ArraySize = 1u;
        cd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        cd.SampleDesc.Count = 1u;
        cd.Usage = D3D11_USAGE_DEFAULT;
        cd.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &cd, NULL, &c->color_tex))) return 0;
    }
    if (!win_check_hr(c, ID3D11Device_CreateRenderTargetView(c->dev, (ID3D11Resource *)c->color_tex, NULL, &c->rtv))) {
        win_release_targets(c);
        return 0;
    }
    if (!win_create_depth_pair(c, w, h, &c->depth_tex, &c->dsv)) {
        win_release_targets(c);
        return 0;
    }
    return 1;
}

#ifndef MAPVK_VSC_TO_VK_EX
#define MAPVK_VSC_TO_VK_EX 3u
#endif
#ifndef RPC_E_CHANGED_MODE
#define RPC_E_CHANGED_MODE ((HRESULT)0x80010106L)
#endif
#ifndef WM_UNICHAR
#define WM_UNICHAR 0x0109u
#endif
#ifndef UNICODE_NOCHAR
#define UNICODE_NOCHAR 0xFFFFu
#endif
#ifndef WM_XBUTTONDOWN
#define WM_XBUTTONDOWN 0x020Bu
#define WM_XBUTTONUP 0x020Cu
#endif
#ifndef GET_XBUTTON_WPARAM
#define GET_XBUTTON_WPARAM(wp) (HIWORD(wp))
#endif

static HWND volatile g_win_main_hwnd = NULL;
static volatile LONG g_win_dpi_inited = 0;

static void fletch_win_init_dpi_awareness(void) {
    if (InterlockedCompareExchange(&g_win_dpi_inited, 1, 0) != 0) return;
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32 != NULL) {
        typedef BOOL (WINAPI *SetProcessDpiAwarenessContextFn)(void *);
        union { FARPROC fp; SetProcessDpiAwarenessContextFn fn; } u;
        u.fp = GetProcAddress(u32, "SetProcessDpiAwarenessContext");
        if (u.fn != NULL) {
            if (u.fn((void *)(intptr_t)-4)) return; /* PER_MONITOR_AWARE_V2 */
            if (u.fn((void *)(intptr_t)-3)) return; /* PER_MONITOR_AWARE */
        }
    }
    HMODULE shcore = LoadLibraryW(L"shcore.dll");
    if (shcore != NULL) {
        typedef HRESULT (WINAPI *SetProcessDpiAwarenessFn)(int);
        union { FARPROC fp; SetProcessDpiAwarenessFn fn; } u;
        u.fp = GetProcAddress(shcore, "SetProcessDpiAwareness");
        if (u.fn != NULL) {
            HRESULT hr = u.fn(2); /* PROCESS_PER_MONITOR_DPI_AWARE */
            if (SUCCEEDED(hr) || hr == E_ACCESSDENIED) { FreeLibrary(shcore); return; }
        }
        FreeLibrary(shcore);
    }
    if (u32 != NULL) {
        typedef BOOL (WINAPI *SetProcessDPIAwareFn)(void);
        union { FARPROC fp; SetProcessDPIAwareFn fn; } u;
        u.fp = GetProcAddress(u32, "SetProcessDPIAware");
        if (u.fn != NULL) (void)u.fn();
    }
}

static void fletch_win_adjust_rect_dpi(RECT *r, DWORD style, UINT dpi) {
    typedef BOOL (WINAPI *AdjustWindowRectExForDpiFn)(LPRECT, DWORD, BOOL, DWORD, UINT);
    static AdjustWindowRectExForDpiFn pAdj = NULL;
    static int probed = 0;
    if (!probed) {
        HMODULE u32 = GetModuleHandleW(L"user32.dll");
        if (u32 != NULL) {
            union { FARPROC fp; AdjustWindowRectExForDpiFn fn; } u;
            u.fp = GetProcAddress(u32, "AdjustWindowRectExForDpi");
            pAdj = u.fn;
        }
        probed = 1;
    }
    if (pAdj != NULL && dpi >= 24u && dpi <= 768u) {
        (void)pAdj(r, style, FALSE, 0u, dpi);
    } else {
        AdjustWindowRect(r, style, FALSE);
    }
}

static int win_utf8_to_wide(const char *src, wchar_t *dst, int dst_cap) {
    if (dst == NULL || dst_cap <= 0) return 0;
    dst[0] = L'\0';
    if (src == NULL || src[0] == '\0') return 0;
    int n = MultiByteToWideChar(CP_UTF8, 0u, src, -1, dst, dst_cap);
    if (n <= 0) { dst[0] = L'\0'; return 0; }
    return n - 1;
}

static uint32_t win_resolve_vk(WPARAM wp, LPARAM lp) {
    uint32_t vk = (uint32_t)wp;
    uint32_t scancode = (uint32_t)((lp >> 16) & 0xFFu);
    int extended = ((lp >> 24) & 1) != 0;
    switch (vk) {
        case VK_SHIFT: {
            uint32_t mapped = (uint32_t)MapVirtualKeyW(scancode, MAPVK_VSC_TO_VK_EX);
            return (mapped == VK_LSHIFT || mapped == VK_RSHIFT) ? mapped : VK_LSHIFT;
        }
        case VK_CONTROL:
            return extended ? VK_RCONTROL : VK_LCONTROL;
        case VK_MENU:
            return extended ? VK_RMENU : VK_LMENU;
        default:
            return vk;
    }
}

static void win_mouse_btn_down(FletchWinCtx *c, HWND hwnd, uint32_t btn) {
    if (c->mouse_buttons_down == 0u) SetCapture(hwnd);
    c->mouse_buttons_down |= (1u << btn);
    win_push_event(c, FLETCH_WIN_EV_MOUSE_DOWN, btn, 0.0f, 0.0f);
}

static void win_mouse_btn_up(FletchWinCtx *c, HWND hwnd, uint32_t btn) {
    c->mouse_buttons_down &= ~(1u << btn);
    if (c->mouse_buttons_down == 0u && GetCapture() == hwnd) ReleaseCapture();
    win_push_event(c, FLETCH_WIN_EV_MOUSE_UP, btn, 0.0f, 0.0f);
}

static void win_release_all_mouse_btns(FletchWinCtx *c) {
    uint32_t mask = c->mouse_buttons_down;
    c->mouse_buttons_down = 0u;
    for (uint32_t btn = 0u; btn < 5u; btn++) {
        if ((mask & (1u << btn)) != 0u) {
            win_push_event(c, FLETCH_WIN_EV_MOUSE_UP, btn, 0.0f, 0.0f);
        }
    }
}

static LRESULT CALLBACK fletch_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)lp;
        if (cs != NULL && cs->lpCreateParams != NULL) {
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
        case WM_SETCURSOR:
            if (c != NULL && LOWORD(lp) == HTCLIENT) {
                if (c->cursor_hidden) { SetCursor(NULL); return TRUE; }
                if (c->current_cursor != NULL) { SetCursor(c->current_cursor); return TRUE; }
            }
            return DefWindowProcW(hwnd, msg, wp, lp);
        case 0x02E0u: /* WM_DPICHANGED */
            if (c != NULL) {
                uint32_t dpi = (uint32_t)LOWORD(wp);
                if (dpi >= 24u && dpi <= 768u) c->backing_scale = (float)dpi / 96.0f;
                uint32_t old_w = c->width;
                uint32_t old_h = c->height;
                const RECT *suggested = (const RECT *)lp;
                if (suggested != NULL) {
                    SetWindowPos(
                        hwnd, NULL,
                        suggested->left, suggested->top,
                        suggested->right - suggested->left,
                        suggested->bottom - suggested->top,
                        SWP_NOZORDER | SWP_NOACTIVATE
                    );
                }
                if (c->width == old_w && c->height == old_h) {
                    win_push_event(c, FLETCH_WIN_EV_RESIZE, 0u, (float)c->width, (float)c->height);
                }
            }
            return 0;
        case WM_SYSCOMMAND:
            if ((wp & 0xFFF0u) == SC_KEYMENU) return 0;
            return DefWindowProcW(hwnd, msg, wp, lp);
        case WM_CLOSE:
            if (c != NULL) win_push_event(c, FLETCH_WIN_EV_CLOSE, 0u, 0.0f, 0.0f);
            return 0;
        case WM_DESTROY:
            if (c != NULL) PostQuitMessage(0);
            return 0;
        case WM_KEYDOWN:
            if (c != NULL) {
                uint32_t rep = ((lp >> 30) & 1) != 0 ? 1u : 0u;
                win_push_event(c, rep ? FLETCH_WIN_EV_KEY_REPEAT : FLETCH_WIN_EV_KEY_DOWN, win_resolve_vk(wp, lp), 0.0f, 0.0f);
            }
            return 0;
        case WM_SYSKEYDOWN:
            if (c != NULL) {
                uint32_t rep = ((lp >> 30) & 1) != 0 ? 1u : 0u;
                win_push_event(c, rep ? FLETCH_WIN_EV_KEY_REPEAT : FLETCH_WIN_EV_KEY_DOWN, win_resolve_vk(wp, lp), 0.0f, 0.0f);
            }
            if (wp == VK_F4 && (((lp >> 29) & 1) != 0)) {
                return DefWindowProcW(hwnd, msg, wp, lp);
            }
            return 0;
        case WM_KEYUP:
        case WM_SYSKEYUP:
            if (c != NULL) win_push_event(c, FLETCH_WIN_EV_KEY_UP, win_resolve_vk(wp, lp), 0.0f, 0.0f);
            return 0;
        case WM_CHAR:
            if (c != NULL) {
                uint32_t ch = (uint32_t)wp;
                if (ch >= 0xD800u && ch <= 0xDBFFu) {
                    c->pending_high_surrogate = (uint16_t)ch;
                } else if (ch >= 0xDC00u && ch <= 0xDFFFu && c->pending_high_surrogate != 0u) {
                    uint32_t cp = 0x10000u + (((uint32_t)(c->pending_high_surrogate - 0xD800u) << 10) | (ch - 0xDC00u));
                    c->pending_high_surrogate = 0u;
                    win_push_event(c, FLETCH_WIN_EV_CHAR, cp, 0.0f, 0.0f);
                } else {
                    c->pending_high_surrogate = 0u;
                    if (ch >= 32u && ch != 127u && (ch < 0xD800u || ch > 0xDFFFu)) {
                        win_push_event(c, FLETCH_WIN_EV_CHAR, ch, 0.0f, 0.0f);
                    }
                }
            }
            return 0;
        case WM_UNICHAR:
            if (wp == UNICODE_NOCHAR) return TRUE;
            if (c != NULL) {
                c->pending_high_surrogate = 0u;
                uint32_t ch = (uint32_t)wp;
                if (ch >= 32u && ch != 127u && ch <= 0x10FFFFu && (ch < 0xD800u || ch > 0xDFFFu)) {
                    win_push_event(c, FLETCH_WIN_EV_CHAR, ch, 0.0f, 0.0f);
                }
            }
            return 0;
        case WM_KILLFOCUS:
            if (c != NULL) {
                c->pending_high_surrogate = 0u;
                win_release_all_mouse_btns(c);
                if (c->cursor_locked) ClipCursor(NULL);
                for (DWORD ri = 0u; ri < 4u; ri++) {
                    if (c->rumble_active[ri]) {
                        XINPUT_VIBRATION zv = { 0u, 0u };
                        (void)XInputSetState(ri, &zv);
                        c->rumble_active[ri] = 0u;
                        c->rumble_end_ms[ri] = 0u;
                    }
                }
            }
            return 0;
        case WM_SETFOCUS:
            if (c != NULL && c->cursor_locked && !c->offscreen) {
                RECT cr;
                if (GetClientRect(hwnd, &cr)) {
                    POINT p0 = { cr.left, cr.top };
                    POINT p1 = { cr.right, cr.bottom };
                    ClientToScreen(hwnd, &p0);
                    ClientToScreen(hwnd, &p1);
                    RECT sr = { p0.x, p0.y, p1.x, p1.y };
                    ClipCursor(&sr);
                }
            }
            return 0;
        case WM_CAPTURECHANGED:
            if (c != NULL && (HWND)lp != hwnd) {
                win_release_all_mouse_btns(c);
            }
            return 0;
        case WM_DROPFILES:
            if (c != NULL) {
                HDROP hd = (HDROP)wp;
                UINT cnt = DragQueryFileW(hd, 0xFFFFFFFFu, NULL, 0u);
                for (UINT i = 0u; i < cnt && c->drop_count < 32u; i++) {
                    wchar_t wbuf[1024];
                    UINT wlen = DragQueryFileW(hd, i, wbuf, 1024u);
                    if (wlen > 0u) {
                        int ulen = WideCharToMultiByte(CP_UTF8, 0u, wbuf, (int)wlen, c->drop_paths[c->drop_tail], 1023, NULL, NULL);
                        if (ulen > 0) {
                            c->drop_paths[c->drop_tail][ulen] = '\0';
                            c->drop_tail = (c->drop_tail + 1u) % 32u;
                            c->drop_count += 1u;
                        }
                    }
                }
                DragFinish(hd);
            }
            return 0;
        case WM_IME_COMPOSITION:
            if (c != NULL) {
                HIMC himc = ImmGetContext(hwnd);
                if (himc != NULL) {
                    if ((lp & GCS_COMPSTR) != 0) {
                        LONG bytes = ImmGetCompositionStringW(himc, GCS_COMPSTR, NULL, 0u);
                        if (bytes > 0) {
                            size_t wcount = (size_t)bytes / sizeof(wchar_t);
                            if (wcount > 255u) wcount = 255u;
                            wchar_t wbuf[256];
                            ImmGetCompositionStringW(himc, GCS_COMPSTR, wbuf, (DWORD)(wcount * sizeof(wchar_t)));
                            int ulen = WideCharToMultiByte(CP_UTF8, 0u, wbuf, (int)wcount, c->ime_preedit, 511, NULL, NULL);
                            c->ime_preedit[ulen > 0 ? ulen : 0] = '\0';
                            c->ime_cursor = (ulen > 0) ? (uint32_t)ulen : 0u;
                        } else {
                            c->ime_preedit[0] = '\0';
                            c->ime_cursor = 0u;
                        }
                    }
                    ImmReleaseContext(hwnd, himc);
                }
            }
            return DefWindowProcW(hwnd, msg, wp, lp);
        case WM_IME_ENDCOMPOSITION:
            if (c != NULL) {
                c->ime_preedit[0] = '\0';
                c->ime_cursor = 0u;
            }
            return DefWindowProcW(hwnd, msg, wp, lp);
        case WM_LBUTTONDOWN:
            if (c != NULL) win_mouse_btn_down(c, hwnd, 0u);
            return 0;
        case WM_LBUTTONUP:
            if (c != NULL) win_mouse_btn_up(c, hwnd, 0u);
            return 0;
        case WM_RBUTTONDOWN:
            if (c != NULL) win_mouse_btn_down(c, hwnd, 1u);
            return 0;
        case WM_RBUTTONUP:
            if (c != NULL) win_mouse_btn_up(c, hwnd, 1u);
            return 0;
        case WM_MBUTTONDOWN:
            if (c != NULL) win_mouse_btn_down(c, hwnd, 2u);
            return 0;
        case WM_MBUTTONUP:
            if (c != NULL) win_mouse_btn_up(c, hwnd, 2u);
            return 0;
        case WM_XBUTTONDOWN:
            if (c != NULL) {
                uint32_t xb = (GET_XBUTTON_WPARAM(wp) == 1u) ? 3u : 4u;
                win_mouse_btn_down(c, hwnd, xb);
            }
            return TRUE;
        case WM_XBUTTONUP:
            if (c != NULL) {
                uint32_t xb = (GET_XBUTTON_WPARAM(wp) == 1u) ? 3u : 4u;
                win_mouse_btn_up(c, hwnd, xb);
            }
            return TRUE;
        case WM_MOUSEMOVE:
            if (c != NULL) {
                float mx = (float)(short)(lp & 0xFFFF);
                float my = (float)(short)((lp >> 16) & 0xFFFF);
                win_push_event(c, FLETCH_WIN_EV_MOUSE_MOVE, 0u, mx, my);
            }
            return 0;
        case WM_MOUSEWHEEL:
            if (c != NULL) {
                float dy = (float)GET_WHEEL_DELTA_WPARAM(wp) / (float)WHEEL_DELTA;
                win_push_event(c, FLETCH_WIN_EV_MOUSE_WHEEL, 0u, 0.0f, dy);
            }
            return 0;
        case WM_SIZE:
            if (c != NULL) {
                uint32_t nw = (uint32_t)(lp & 0xFFFF);
                uint32_t nh = (uint32_t)((lp >> 16) & 0xFFFF);
                if (nw > 0u && nh > 0u && (nw != c->width || nh != c->height || c->rtv == NULL)) {
                    c->width = nw;
                    c->height = nh;
                    if (c->swap != NULL && c->d3d_ready) {
                        ID3D11DeviceContext_OMSetRenderTargets(c->ic, 0u, NULL, NULL);
                        win_release_targets(c);
                        HRESULT hr = IDXGISwapChain_ResizeBuffers(c->swap, 0u, nw, nh, DXGI_FORMAT_UNKNOWN, 0u);
                        if (SUCCEEDED(hr)) {
                            (void)win_create_main_targets(c, nw, nh);
                        } else if (win_hr_device_lost(hr)) {
                            c->d3d_ready = 0;
                        }
                    }
                    win_push_event(c, FLETCH_WIN_EV_RESIZE, 0u, (float)nw, (float)nh);
                }
            }
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

static int win_compile_hlsl(const char *src, const char *entry, const char *profile, ID3DBlob **out_blob) {
    ID3DBlob *err = NULL;
    HRESULT hr = D3DCompile(src, strlen(src), "fletch.hlsl", NULL, NULL, entry, profile, 0u, 0u, out_blob, &err);
    if (err != NULL) ID3D10Blob_Release(err);
    return SUCCEEDED(hr) && *out_blob != NULL;
}

static int win_init_d3d(FletchWinCtx *c, HWND hwnd, uint32_t w, uint32_t h) {
    D3D_DRIVER_TYPE drivers[2] = { D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP };
    HRESULT hr = E_FAIL;
    for (int i = 0; i < 2; i++) {
        if (hwnd != NULL) {
            DXGI_SWAP_CHAIN_DESC sd;
            memset(&sd, 0, sizeof(sd));
            sd.BufferCount = 2u;
            sd.BufferDesc.Width = w;
            sd.BufferDesc.Height = h;
            sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            sd.OutputWindow = hwnd;
            sd.SampleDesc.Count = 1u;
            sd.Windowed = TRUE;
            sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
            hr = D3D11CreateDeviceAndSwapChain(
                NULL, drivers[i], NULL, 0u, NULL, 0u, D3D11_SDK_VERSION,
                &sd, &c->swap, &c->dev, NULL, &c->ic
            );
        } else {
            hr = D3D11CreateDevice(
                NULL, drivers[i], NULL, 0u, NULL, 0u, D3D11_SDK_VERSION,
                &c->dev, NULL, &c->ic
            );
        }
        if (SUCCEEDED(hr) && c->dev != NULL && c->ic != NULL) {
            c->is_warp = (drivers[i] == D3D_DRIVER_TYPE_WARP) ? 1 : 0;
            break;
        }
    }
    if (c->dev == NULL || c->ic == NULL) return 0;

    if (!win_create_main_targets(c, w, h)) return 0;

    ID3DBlob *vs2b = NULL, *vs3b = NULL, *vs3ib = NULL, *vsshb = NULL, *vsshib = NULL, *vsskyb = NULL;
    ID3DBlob *psb = NULL, *ps3b = NULL, *psskyb = NULL;
    if (!win_compile_hlsl(kFletchHlsl2D, "vs_main", "vs_5_0", &vs2b)) return 0;
    if (!win_compile_hlsl(kFletchHlsl3D, "vs_main", "vs_5_0", &vs3b) ||
        !win_compile_hlsl(kFletchHlsl3DInst, "vs_main", "vs_5_0", &vs3ib) ||
        !win_compile_hlsl(kFletchHlslShadow, "vs_main", "vs_5_0", &vsshb) ||
        !win_compile_hlsl(kFletchHlslShadowInst, "vs_main", "vs_5_0", &vsshib) ||
        !win_compile_hlsl(kFletchHlslSkyboxVs, "vs_main", "vs_5_0", &vsskyb) ||
        !win_compile_hlsl(kFletchHlslPs, "ps_main", "ps_5_0", &psb) ||
        !win_compile_hlsl(kFletchHlslPs3D, "ps_main", "ps_5_0", &ps3b) ||
        !win_compile_hlsl(kFletchHlslSkyboxPs, "ps_main", "ps_5_0", &psskyb)) {
        if (vs2b) ID3D10Blob_Release(vs2b);
        if (vs3b) ID3D10Blob_Release(vs3b);
        if (vs3ib) ID3D10Blob_Release(vs3ib);
        if (vsshb) ID3D10Blob_Release(vsshb);
        if (vsshib) ID3D10Blob_Release(vsshib);
        if (vsskyb) ID3D10Blob_Release(vsskyb);
        if (psb) ID3D10Blob_Release(psb);
        if (ps3b) ID3D10Blob_Release(ps3b);
        if (psskyb) ID3D10Blob_Release(psskyb);
        return 0;
    }

    int ok = 1;
    ok = ok && SUCCEEDED(ID3D11Device_CreateVertexShader(c->dev, ID3D10Blob_GetBufferPointer(vs2b), ID3D10Blob_GetBufferSize(vs2b), NULL, &c->vs2d));
    ok = ok && SUCCEEDED(ID3D11Device_CreateVertexShader(c->dev, ID3D10Blob_GetBufferPointer(vs3b), ID3D10Blob_GetBufferSize(vs3b), NULL, &c->vs3d));
    ok = ok && SUCCEEDED(ID3D11Device_CreateVertexShader(c->dev, ID3D10Blob_GetBufferPointer(vs3ib), ID3D10Blob_GetBufferSize(vs3ib), NULL, &c->vs3d_inst));
    ok = ok && SUCCEEDED(ID3D11Device_CreateVertexShader(c->dev, ID3D10Blob_GetBufferPointer(vsshb), ID3D10Blob_GetBufferSize(vsshb), NULL, &c->vs_shadow));
    ok = ok && SUCCEEDED(ID3D11Device_CreateVertexShader(c->dev, ID3D10Blob_GetBufferPointer(vsshib), ID3D10Blob_GetBufferSize(vsshib), NULL, &c->vs_shadow_inst));
    ok = ok && SUCCEEDED(ID3D11Device_CreateVertexShader(c->dev, ID3D10Blob_GetBufferPointer(vsskyb), ID3D10Blob_GetBufferSize(vsskyb), NULL, &c->vs_sky));
    ok = ok && SUCCEEDED(ID3D11Device_CreatePixelShader(c->dev, ID3D10Blob_GetBufferPointer(psb), ID3D10Blob_GetBufferSize(psb), NULL, &c->ps));
    ok = ok && SUCCEEDED(ID3D11Device_CreatePixelShader(c->dev, ID3D10Blob_GetBufferPointer(ps3b), ID3D10Blob_GetBufferSize(ps3b), NULL, &c->ps3d));
    ok = ok && SUCCEEDED(ID3D11Device_CreatePixelShader(c->dev, ID3D10Blob_GetBufferPointer(psskyb), ID3D10Blob_GetBufferSize(psskyb), NULL, &c->ps_sky));
    {
        ID3DBlob *psdrb = NULL;
        if (win_compile_hlsl(kFletchHlslDepthResPs, "ps_main", "ps_5_0", &psdrb)) {
            (void)ID3D11Device_CreatePixelShader(c->dev, ID3D10Blob_GetBufferPointer(psdrb), ID3D10Blob_GetBufferSize(psdrb), NULL, &c->ps_depth_res);
            ID3D10Blob_Release(psdrb);
        }
    }

    D3D11_INPUT_ELEMENT_DESC ie2[3] = {
        { "POSITION", 0u, DXGI_FORMAT_R32G32_FLOAT, 0u, 0u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
        { "TEXCOORD", 0u, DXGI_FORMAT_R32G32_FLOAT, 0u, 8u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
        { "COLOR",    0u, DXGI_FORMAT_R8G8B8A8_UNORM, 0u, 16u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
    };
    D3D11_INPUT_ELEMENT_DESC ie3[4] = {
        { "POSITION", 0u, DXGI_FORMAT_R32G32B32_FLOAT, 0u, 0u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
        { "NORMAL",   0u, DXGI_FORMAT_R32G32B32_FLOAT, 0u, 12u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
        { "TEXCOORD", 0u, DXGI_FORMAT_R32G32_FLOAT, 0u, 24u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
        { "COLOR",    0u, DXGI_FORMAT_R8G8B8A8_UNORM, 0u, 32u, D3D11_INPUT_PER_VERTEX_DATA, 0u },
    };
    ok = ok && SUCCEEDED(ID3D11Device_CreateInputLayout(c->dev, ie2, 3u, ID3D10Blob_GetBufferPointer(vs2b), ID3D10Blob_GetBufferSize(vs2b), &c->il2d));
    ok = ok && SUCCEEDED(ID3D11Device_CreateInputLayout(c->dev, ie3, 4u, ID3D10Blob_GetBufferPointer(vs3b), ID3D10Blob_GetBufferSize(vs3b), &c->il3d));
    ID3D10Blob_Release(vs2b); ID3D10Blob_Release(vs3b); ID3D10Blob_Release(vs3ib);
    ID3D10Blob_Release(vsshb); ID3D10Blob_Release(vsshib); ID3D10Blob_Release(vsskyb);
    ID3D10Blob_Release(psb); ID3D10Blob_Release(ps3b); ID3D10Blob_Release(psskyb);
    if (!ok) return 0;

    D3D11_BUFFER_DESC cbd;
    memset(&cbd, 0, sizeof(cbd));
    cbd.ByteWidth = (UINT)sizeof(FletchWinUniforms2D);
    cbd.Usage = D3D11_USAGE_DEFAULT;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    if (FAILED(ID3D11Device_CreateBuffer(c->dev, &cbd, NULL, &c->cb2d))) return 0;
    cbd.ByteWidth = (UINT)sizeof(FletchWinUniforms3D);
    if (FAILED(ID3D11Device_CreateBuffer(c->dev, &cbd, NULL, &c->cb3d))) return 0;
    cbd.ByteWidth = (UINT)sizeof(FletchWinEnvShadowUniforms);
    if (FAILED(ID3D11Device_CreateBuffer(c->dev, &cbd, NULL, &c->cb_env))) return 0;
    cbd.ByteWidth = (UINT)sizeof(FletchWinExt3DUniforms);
    if (FAILED(ID3D11Device_CreateBuffer(c->dev, &cbd, NULL, &c->cb_ext3d))) return 0;
    cbd.ByteWidth = (UINT)sizeof(FletchWinShader3DScene);
    if (FAILED(ID3D11Device_CreateBuffer(c->dev, &cbd, NULL, &c->cb_c3d_scene))) return 0;
    cbd.ByteWidth = 1024u;
    if (FAILED(ID3D11Device_CreateBuffer(c->dev, &cbd, NULL, &c->cb_c3d_params))) return 0;
    memset(&c->ext3d, 0, sizeof(c->ext3d));
    c->ext3d.pbr_ext[2] = 0.2f;
    c->ext3d.extra_meta[1] = 1.0f;
    c->ext3d.fog_height[2] = 1.0f;
    c->ext_dirty = 1;
    cbd.ByteWidth = (UINT)sizeof(FletchWinSkyboxUniforms);
    if (FAILED(ID3D11Device_CreateBuffer(c->dev, &cbd, NULL, &c->cb_sky))) return 0;
    cbd.ByteWidth = 32u;
    if (FAILED(ID3D11Device_CreateBuffer(c->dev, &cbd, NULL, &c->cb_sh_frame))) return 0;
    cbd.ByteWidth = 4096u;
    if (FAILED(ID3D11Device_CreateBuffer(c->dev, &cbd, NULL, &c->cb_sh_params))) return 0;

    D3D11_RASTERIZER_DESC rd;
    memset(&rd, 0, sizeof(rd));
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.FrontCounterClockwise = TRUE;
    rd.ScissorEnable = TRUE;
    rd.DepthClipEnable = TRUE;
    if (FAILED(ID3D11Device_CreateRasterizerState(c->dev, &rd, &c->rs))) return 0;
    const D3D11_CULL_MODE cull_modes[3] = { D3D11_CULL_NONE, D3D11_CULL_BACK, D3D11_CULL_FRONT };
    for (uint32_t cm = 0u; cm < 3u; cm++) {
        rd.CullMode = cull_modes[cm];
        if (FAILED(ID3D11Device_CreateRasterizerState(c->dev, &rd, &c->rs3d[cm]))) return 0;
    }

    D3D11_DEPTH_STENCIL_DESC dsd;
    memset(&dsd, 0, sizeof(dsd));
    dsd.DepthEnable = FALSE;
    dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    dsd.DepthFunc = D3D11_COMPARISON_ALWAYS;
    if (FAILED(ID3D11Device_CreateDepthStencilState(c->dev, &dsd, &c->ds2d))) return 0;
    const D3D11_COMPARISON_FUNC cmp_fns[3] = { D3D11_COMPARISON_LESS, D3D11_COMPARISON_LESS_EQUAL, D3D11_COMPARISON_ALWAYS };
    for (uint32_t dt = 0u; dt < 3u; dt++) {
        for (uint32_t dw = 0u; dw < 2u; dw++) {
            dsd.DepthEnable = TRUE;
            dsd.DepthWriteMask = dw ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
            dsd.DepthFunc = cmp_fns[dt];
            if (FAILED(ID3D11Device_CreateDepthStencilState(c->dev, &dsd, &c->ds3d_states[dt][dw]))) return 0;
        }
    }
    c->ds3d = c->ds3d_states[0][1];
    ID3D11DepthStencilState_AddRef(c->ds3d);
    c->depth_test_3d = 0u;
    c->depth_write_3d = 1u;
    c->cull_mode_3d = 0u;
    dsd.DepthEnable = TRUE;
    dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    dsd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    if (FAILED(ID3D11Device_CreateDepthStencilState(c->dev, &dsd, &c->ds_sky))) return 0;
    dsd.DepthEnable = TRUE;
    dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    dsd.DepthFunc = D3D11_COMPARISON_ALWAYS;
    (void)ID3D11Device_CreateDepthStencilState(c->dev, &dsd, &c->ds_depth_res);

    for (uint32_t m = 0u; m < 4u; m++) {
        D3D11_BLEND_DESC bd;
        memset(&bd, 0, sizeof(bd));
        D3D11_RENDER_TARGET_BLEND_DESC *rt = &bd.RenderTarget[0];
        rt->BlendEnable = TRUE;
        rt->BlendOp = D3D11_BLEND_OP_ADD;
        rt->BlendOpAlpha = D3D11_BLEND_OP_ADD;
        rt->RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        if (m == 1u) {
            rt->SrcBlend = D3D11_BLEND_SRC_ALPHA;
            rt->DestBlend = D3D11_BLEND_ONE;
            rt->SrcBlendAlpha = D3D11_BLEND_ZERO;
            rt->DestBlendAlpha = D3D11_BLEND_ONE;
        } else if (m == 2u) {
            rt->SrcBlend = D3D11_BLEND_DEST_COLOR;
            rt->DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
            rt->SrcBlendAlpha = D3D11_BLEND_ZERO;
            rt->DestBlendAlpha = D3D11_BLEND_ONE;
        } else if (m == 3u) {
            rt->SrcBlend = D3D11_BLEND_ONE;
            rt->DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
            rt->SrcBlendAlpha = D3D11_BLEND_ONE;
            rt->DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        } else {
            rt->SrcBlend = D3D11_BLEND_SRC_ALPHA;
            rt->DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
            rt->SrcBlendAlpha = D3D11_BLEND_ONE;
            rt->DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        }
        if (FAILED(ID3D11Device_CreateBlendState(c->dev, &bd, &c->blend[m]))) return 0;
    }

    const UINT aniso_vals[5] = { 1u, 2u, 4u, 8u, 16u };
    for (uint32_t fi = 0u; fi < 3u; fi++) {
        for (uint32_t wi = 0u; wi < 2u; wi++) {
            for (uint32_t ai = 0u; ai < 5u; ai++) {
                D3D11_SAMPLER_DESC sd;
                memset(&sd, 0, sizeof(sd));
                if (fi > 0u && ai > 0u) {
                    sd.Filter = D3D11_FILTER_ANISOTROPIC;
                    sd.MaxAnisotropy = aniso_vals[ai];
                    sd.MaxLOD = D3D11_FLOAT32_MAX;
                } else {
                    sd.Filter = (fi == 2u) ? D3D11_FILTER_MIN_MAG_MIP_LINEAR : ((fi == 1u) ? D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT : D3D11_FILTER_MIN_MAG_MIP_POINT);
                    sd.MaxAnisotropy = 1u;
                    sd.MaxLOD = (fi == 2u) ? D3D11_FLOAT32_MAX : 0.0f;
                }
                D3D11_TEXTURE_ADDRESS_MODE am = (wi != 0u) ? D3D11_TEXTURE_ADDRESS_WRAP : D3D11_TEXTURE_ADDRESS_CLAMP;
                sd.AddressU = am;
                sd.AddressV = am;
                sd.AddressW = am;
                sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
                if (FAILED(ID3D11Device_CreateSamplerState(c->dev, &sd, &c->samplers[fi * 10u + wi * 5u + ai]))) return 0;
            }
        }
    }
    {
        D3D11_SAMPLER_DESC sd;
        memset(&sd, 0, sizeof(sd));
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
        sd.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
        sd.MaxLOD = 0.0f;
        if (FAILED(ID3D11Device_CreateSamplerState(c->dev, &sd, &c->shadow_sampler))) return 0;
    }

    UINT msaa_q_c = 0u;
    UINT msaa_q_d = 0u;
    UINT msaa_q_h = 0u;
    if (SUCCEEDED(ID3D11Device_CheckMultisampleQualityLevels(c->dev, DXGI_FORMAT_R8G8B8A8_UNORM, 4u, &msaa_q_c)) &&
        msaa_q_c > 0u &&
        SUCCEEDED(ID3D11Device_CheckMultisampleQualityLevels(c->dev, DXGI_FORMAT_D32_FLOAT, 4u, &msaa_q_d)) &&
        msaa_q_d > 0u) {
        c->msaa4_supported = 1;
        c->msaa4_quality = 0u;
    }
    if (c->msaa4_supported &&
        SUCCEEDED(ID3D11Device_CheckMultisampleQualityLevels(c->dev, DXGI_FORMAT_R16G16B16A16_FLOAT, 4u, &msaa_q_h)) &&
        msaa_q_h > 0u) {
        c->msaa4_hdr_supported = 1;
    }

    float one_f = 1.0f;
    D3D11_TEXTURE2D_DESC dsh;
    memset(&dsh, 0, sizeof(dsh));
    dsh.Width = 1u; dsh.Height = 1u; dsh.MipLevels = 1u; dsh.ArraySize = 1u;
    dsh.Format = DXGI_FORMAT_R32_FLOAT; dsh.SampleDesc.Count = 1u;
    dsh.Usage = D3D11_USAGE_IMMUTABLE; dsh.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA dsd_init;
    dsd_init.pSysMem = &one_f; dsd_init.SysMemPitch = 4u; dsd_init.SysMemSlicePitch = 4u;
    if (FAILED(ID3D11Device_CreateTexture2D(c->dev, &dsh, &dsd_init, &c->dummy_shadow_tex))) return 0;
    if (FAILED(ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)c->dummy_shadow_tex, NULL, &c->dummy_shadow_srv))) return 0;

    uint8_t white_px[4] = { 255u, 255u, 255u, 255u };
    D3D11_TEXTURE2D_DESC wtd;
    memset(&wtd, 0, sizeof(wtd));
    wtd.Width = 1u;
    wtd.Height = 1u;
    wtd.MipLevels = 1u;
    wtd.ArraySize = 1u;
    wtd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    wtd.SampleDesc.Count = 1u;
    wtd.Usage = D3D11_USAGE_IMMUTABLE;
    wtd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA init_d;
    init_d.pSysMem = white_px;
    init_d.SysMemPitch = 4u;
    init_d.SysMemSlicePitch = 4u;
    if (FAILED(ID3D11Device_CreateTexture2D(c->dev, &wtd, &init_d, &c->white_tex))) return 0;
    if (FAILED(ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)c->white_tex, NULL, &c->white_srv))) return 0;

    c->d3d_ready = 1;
    return 1;
}

static void win_active_target(
    FletchWinCtx *c,
    ID3D11RenderTargetView **out_rtv,
    ID3D11DepthStencilView **out_dsv,
    uint32_t *out_w,
    uint32_t *out_h
) {
    if (c->rt_depth > 0) {
        FletchWinRtSlot *rt = &c->rt[c->rt_stack[c->rt_depth - 1]];
        *out_rtv = (rt->msaa_samples > 1u && rt->msaa_rtv != NULL) ? rt->msaa_rtv : rt->rtv;
        *out_dsv = (rt->msaa_samples > 1u && rt->msaa_dsv != NULL) ? rt->msaa_dsv : rt->dsv;
        *out_w = rt->width;
        *out_h = rt->height;
    } else {
        *out_rtv = c->rtv;
        *out_dsv = c->dsv;
        *out_w = c->width;
        *out_h = c->height;
    }
}

static int32_t validate_cmds(size_t index_count, const FletchWinDrawCmd *cmds, size_t cmd_count) {
    for (size_t i = 0u; i < cmd_count; i++) {
        size_t first = (size_t)cmds[i].first_index;
        size_t count = (size_t)cmds[i].index_count;
        if (first > index_count || count > index_count - first) return 0;
    }
    return 1;
}

static uint32_t win_alloc_tex_slot(FletchWinCtx *c) {
    if (c->tex_free_len > 0u) {
        return c->tex_free[--c->tex_free_len];
    }
    if (c->tex_len == c->tex_cap) {
        size_t nc = c->tex_cap == 0u ? 16u : c->tex_cap * 2u;
        FletchWinTexSlot *nt = (FletchWinTexSlot *)realloc(c->tex, nc * sizeof(FletchWinTexSlot));
        if (nt == NULL) return UINT32_MAX;
        memset(nt + c->tex_cap, 0, (nc - c->tex_cap) * sizeof(FletchWinTexSlot));
        c->tex = nt;
        c->tex_cap = nc;
    }
    uint32_t slot = (uint32_t)c->tex_len++;
    c->tex[slot].gen = 1u;
    return slot;
}

static int win_active_is_hdr(const FletchWinCtx *c) {
    if (c->rt_depth > 0) {
        int32_t rt_i = c->rt_stack[c->rt_depth - 1];
        if (rt_i >= 0 && (size_t)rt_i < c->rt_len && c->rt[rt_i].alive) {
            return c->rt[rt_i].hdr != 0u;
        }
    }
    return 0;
}

static int win_is_active_rt_tex(const FletchWinCtx *c, uint32_t slot, uint32_t gen) {
    if (c->rt_depth <= 0 || gen == 0u) return 0;
    int32_t rt_i = c->rt_stack[c->rt_depth - 1];
    if (rt_i < 0 || (size_t)rt_i >= c->rt_len || !c->rt[rt_i].alive) return 0;
    if (c->rt[rt_i].tex_slot == slot && c->rt[rt_i].tex_gen == gen) return 1;
    if (c->rt[rt_i].depth_tex_gen != 0u && c->rt[rt_i].depth_tex_slot == slot && c->rt[rt_i].depth_tex_gen == gen) return 1;
    return 0;
}

static void win_unbind_ps_srvs(FletchWinCtx *c) {
    ID3D11ShaderResourceView *nulls[12] = { NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };
    ID3D11DeviceContext_PSSetShaderResources(c->ic, 0u, 12u, nulls);
}

static void win_unbind_vs_srvs(FletchWinCtx *c) {
    ID3D11ShaderResourceView *nulls[9] = { NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL };
    ID3D11DeviceContext_VSSetShaderResources(c->ic, 2u, 9u, nulls);
}

static void win_reclaim_tex_slot(FletchWinCtx *c, uint32_t slot) {
    if (slot >= c->tex_len) return;
    c->tex[slot].alive = 0u;
    c->tex[slot].rt_owned = 0u;
    c->tex[slot].is_depth = 0u;
    c->tex[slot].is_compressed = 0u;
    c->tex[slot].mip_levels = 0u;
    if (c->tex_free_len == c->tex_free_cap) {
        size_t nc = c->tex_free_cap == 0u ? 16u : c->tex_free_cap * 2u;
        uint32_t *nf = (uint32_t *)realloc(c->tex_free, nc * sizeof(uint32_t));
        if (nf != NULL) { c->tex_free = nf; c->tex_free_cap = nc; }
    }
    if (c->tex_free_len < c->tex_free_cap) c->tex_free[c->tex_free_len++] = slot;
}

static void win_reclaim_rt_slot(FletchWinCtx *c, uint32_t slot) {
    if (slot >= c->rt_len) return;
    c->rt[slot].alive = 0u;
    if (c->rt_free_len == c->rt_free_cap) {
        size_t nc = c->rt_free_cap == 0u ? 8u : c->rt_free_cap * 2u;
        uint32_t *nf = (uint32_t *)realloc(c->rt_free, nc * sizeof(uint32_t));
        if (nf != NULL) { c->rt_free = nf; c->rt_free_cap = nc; }
    }
    if (c->rt_free_len < c->rt_free_cap) c->rt_free[c->rt_free_len++] = slot;
}

uint64_t fletch_win_offscreen_create(uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u) return 0u;
    FletchWinCtx *c = (FletchWinCtx *)calloc(1u, sizeof(FletchWinCtx));
    if (c == NULL) return 0u;
    c->offscreen = 1;
    c->width = w;
    c->height = h;
    c->clear_rgba[3] = 255u;
    if (!win_init_d3d(c, NULL, w, h)) {
        fletch_win_destroy((uint64_t)(uintptr_t)c);
        return 0u;
    }
    return (uint64_t)(uintptr_t)c;
}

static float fletch_win_query_dpi_scale(HWND hwnd);

uint64_t fletch_win_window_create(const char *title, uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u) return 0u;
    fletch_win_init_dpi_awareness();
    FletchWinCtx *c = (FletchWinCtx *)calloc(1u, sizeof(FletchWinCtx));
    if (c == NULL) return 0u;
    c->width = w;
    c->height = h;
    c->current_cursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    c->clear_rgba[3] = 255u;

    HINSTANCE inst = GetModuleHandleW(NULL);
    WNDCLASSW wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = fletch_wndproc;
    wc.hInstance = inst;
    wc.lpszClassName = L"FletchWinClass";
    wc.hCursor = c->current_cursor;
    (void)RegisterClassW(&wc);

    wchar_t wtitle[512];
    if (win_utf8_to_wide(title, wtitle, 512) <= 0) {
        wcscpy(wtitle, L"fletch");
    }

    UINT init_dpi = (UINT)(fletch_win_query_dpi_scale(NULL) * 96.0f + 0.5f);
    RECT r = { 0, 0, (LONG)w, (LONG)h };
    fletch_win_adjust_rect_dpi(&r, WS_OVERLAPPEDWINDOW, init_dpi);
    HWND hwnd = CreateWindowExW(
        0u, L"FletchWinClass", wtitle,
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
        NULL, NULL, inst, c
    );
    if (hwnd == NULL) { free(c); return 0u; }

    c->hwnd = hwnd;
    c->backing_scale = fletch_win_query_dpi_scale(hwnd);
    RECT cr;
    if (GetClientRect(hwnd, &cr) && cr.right > cr.left && cr.bottom > cr.top) {
        c->width = (uint32_t)(cr.right - cr.left);
        c->height = (uint32_t)(cr.bottom - cr.top);
    }
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)(uintptr_t)c);
    (void)InterlockedCompareExchangePointer((PVOID volatile *)&g_win_main_hwnd, (PVOID)hwnd, NULL);
    DragAcceptFiles(hwnd, TRUE);
    if (!win_init_d3d(c, hwnd, c->width, c->height)) {
        fletch_win_destroy((uint64_t)(uintptr_t)c);
        return 0u;
    }
    return (uint64_t)(uintptr_t)c;
}

void fletch_win_destroy(uint64_t handle) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->ic != NULL) ID3D11DeviceContext_ClearState(c->ic);
    if (c->rt != NULL) {
        for (size_t i = 0u; i < c->rt_len; i++) {
            if (c->rt[i].msaa_depth_srv != NULL) ID3D11ShaderResourceView_Release(c->rt[i].msaa_depth_srv);
            if (c->rt[i].msaa_dsv != NULL) ID3D11DepthStencilView_Release(c->rt[i].msaa_dsv);
            if (c->rt[i].msaa_depth_tex != NULL) ID3D11Texture2D_Release(c->rt[i].msaa_depth_tex);
            if (c->rt[i].msaa_rtv != NULL) ID3D11RenderTargetView_Release(c->rt[i].msaa_rtv);
            if (c->rt[i].msaa_color_tex != NULL) ID3D11Texture2D_Release(c->rt[i].msaa_color_tex);
            if (c->rt[i].dsv != NULL) ID3D11DepthStencilView_Release(c->rt[i].dsv);
            if (c->rt[i].depth_tex_gen == 0u && c->rt[i].depth_tex != NULL) ID3D11Texture2D_Release(c->rt[i].depth_tex);
            if (c->rt[i].rtv != NULL) ID3D11RenderTargetView_Release(c->rt[i].rtv);
        }
        free(c->rt);
    }
    free(c->rt_free);
    if (c->tex != NULL) {
        for (size_t i = 0u; i < c->tex_len; i++) {
            if (c->tex[i].srv != NULL) ID3D11ShaderResourceView_Release(c->tex[i].srv);
            if (c->tex[i].tex != NULL) ID3D11Texture2D_Release(c->tex[i].tex);
        }
        free(c->tex);
    }
    free(c->tex_free);
    if (c->meshes != NULL) {
        for (size_t i = 0u; i < c->mesh_len; i++) {
            if (c->meshes[i].ib != NULL) ID3D11Buffer_Release(c->meshes[i].ib);
            if (c->meshes[i].vb != NULL) ID3D11Buffer_Release(c->meshes[i].vb);
        }
        free(c->meshes);
    }
    free(c->mesh_free);
    if (c->shadow_srv != NULL) ID3D11ShaderResourceView_Release(c->shadow_srv);
    if (c->shadow_dsv != NULL) ID3D11DepthStencilView_Release(c->shadow_dsv);
    if (c->shadow_tex != NULL) ID3D11Texture2D_Release(c->shadow_tex);
    if (c->dummy_shadow_srv != NULL) ID3D11ShaderResourceView_Release(c->dummy_shadow_srv);
    if (c->dummy_shadow_tex != NULL) ID3D11Texture2D_Release(c->dummy_shadow_tex);
    if (c->white_srv != NULL) ID3D11ShaderResourceView_Release(c->white_srv);
    if (c->white_tex != NULL) ID3D11Texture2D_Release(c->white_tex);
    if (c->shadow_sampler != NULL) ID3D11SamplerState_Release(c->shadow_sampler);
    for (int i = 0; i < 30; i++) {
        if (c->samplers[i] != NULL) ID3D11SamplerState_Release(c->samplers[i]);
    }
    for (int i = 0; i < 4; i++) {
        if (c->blend[i] != NULL) ID3D11BlendState_Release(c->blend[i]);
    }
    if (c->ds_depth_res != NULL) ID3D11DepthStencilState_Release(c->ds_depth_res);
    if (c->ds_sky != NULL) ID3D11DepthStencilState_Release(c->ds_sky);
    if (c->ds3d != NULL) ID3D11DepthStencilState_Release(c->ds3d);
    for (int dt = 0; dt < 3; dt++) {
        for (int dw = 0; dw < 2; dw++) {
            if (c->ds3d_states[dt][dw] != NULL) ID3D11DepthStencilState_Release(c->ds3d_states[dt][dw]);
        }
    }
    if (c->ds2d != NULL) ID3D11DepthStencilState_Release(c->ds2d);
    for (int cm = 0; cm < 3; cm++) {
        if (c->rs3d[cm] != NULL) ID3D11RasterizerState_Release(c->rs3d[cm]);
    }
    if (c->rs != NULL) ID3D11RasterizerState_Release(c->rs);
    if (c->shaders != NULL) {
        for (size_t i = 0u; i < c->sh_len; i++) {
            if (c->shaders[i].ps != NULL) ID3D11PixelShader_Release(c->shaders[i].ps);
            if (c->shaders[i].vs != NULL) ID3D11VertexShader_Release(c->shaders[i].vs);
        }
        free(c->shaders);
    }
    free(c->sh_free);
    if (c->cb_sh_params != NULL) ID3D11Buffer_Release(c->cb_sh_params);
    if (c->cb_sh_frame != NULL) ID3D11Buffer_Release(c->cb_sh_frame);
    if (c->cb_sky != NULL) ID3D11Buffer_Release(c->cb_sky);
    if (c->shaders_3d != NULL) {
        for (size_t i = 0u; i < c->sh3d_len; i++) {
            if (c->shaders_3d[i].ps != NULL) ID3D11PixelShader_Release(c->shaders_3d[i].ps);
            if (c->shaders_3d[i].vs_shadow_inst != NULL) ID3D11VertexShader_Release(c->shaders_3d[i].vs_shadow_inst);
            if (c->shaders_3d[i].vs_shadow != NULL) ID3D11VertexShader_Release(c->shaders_3d[i].vs_shadow);
            if (c->shaders_3d[i].vs_inst != NULL) ID3D11VertexShader_Release(c->shaders_3d[i].vs_inst);
            if (c->shaders_3d[i].vs != NULL) ID3D11VertexShader_Release(c->shaders_3d[i].vs);
        }
        free(c->shaders_3d);
    }
    free(c->sh3d_free);
    if (c->cb_c3d_params != NULL) ID3D11Buffer_Release(c->cb_c3d_params);
    if (c->cb_c3d_scene != NULL) ID3D11Buffer_Release(c->cb_c3d_scene);
    if (c->cb_ext3d != NULL) ID3D11Buffer_Release(c->cb_ext3d);
    if (c->cb_env != NULL) ID3D11Buffer_Release(c->cb_env);
    if (c->cb3d != NULL) ID3D11Buffer_Release(c->cb3d);
    if (c->cb2d != NULL) ID3D11Buffer_Release(c->cb2d);
    if (c->ps_depth_res != NULL) ID3D11PixelShader_Release(c->ps_depth_res);
    if (c->ps_sky != NULL) ID3D11PixelShader_Release(c->ps_sky);
    if (c->ps3d != NULL) ID3D11PixelShader_Release(c->ps3d);
    if (c->ps != NULL) ID3D11PixelShader_Release(c->ps);
    if (c->il3d != NULL) ID3D11InputLayout_Release(c->il3d);
    if (c->vs_sky != NULL) ID3D11VertexShader_Release(c->vs_sky);
    if (c->vs_shadow_inst != NULL) ID3D11VertexShader_Release(c->vs_shadow_inst);
    if (c->vs_shadow != NULL) ID3D11VertexShader_Release(c->vs_shadow);
    if (c->vs3d_inst != NULL) ID3D11VertexShader_Release(c->vs3d_inst);
    if (c->vs3d != NULL) ID3D11VertexShader_Release(c->vs3d);
    if (c->il2d != NULL) ID3D11InputLayout_Release(c->il2d);
    if (c->vs2d != NULL) ID3D11VertexShader_Release(c->vs2d);
    if (c->hwnd != NULL) {
        if (c->cursor_locked) { ClipCursor(NULL); c->cursor_locked = 0; }
        if (c->cursor_hidden) { ShowCursor(TRUE); c->cursor_hidden = 0; }
        (void)InterlockedCompareExchangePointer((PVOID volatile *)&g_win_main_hwnd, NULL, (PVOID)c->hwnd);
        (void)SetWindowLongPtrW(c->hwnd, GWLP_USERDATA, 0);
        c->d3d_ready = 0;
        DestroyWindow(c->hwnd);
        c->hwnd = NULL;
    }
    if (c->dyn_inst_srv != NULL) { ID3D11ShaderResourceView_Release(c->dyn_inst_srv); c->dyn_inst_srv = NULL; }
    if (c->dyn_inst != NULL) { ID3D11Buffer_Release(c->dyn_inst); c->dyn_inst = NULL; }
    if (c->dyn_ib != NULL) { ID3D11Buffer_Release(c->dyn_ib); c->dyn_ib = NULL; }
    if (c->dyn_vb != NULL) { ID3D11Buffer_Release(c->dyn_vb); c->dyn_vb = NULL; }
    for (DWORD ri = 0u; ri < 4u; ri++) {
        if (c->rumble_active[ri]) {
            XINPUT_VIBRATION zv = { 0u, 0u };
            (void)XInputSetState(ri, &zv);
            c->rumble_active[ri] = 0u;
            c->rumble_end_ms[ri] = 0u;
        }
    }
    if (c->staging_tex != NULL) { ID3D11Texture2D_Release(c->staging_tex); c->staging_tex = NULL; }
    win_release_targets(c);
    if (c->swap != NULL) { IDXGISwapChain_Release(c->swap); c->swap = NULL; }
    if (c->ic != NULL) { ID3D11DeviceContext_Release(c->ic); c->ic = NULL; }
    if (c->dev != NULL) { ID3D11Device_Release(c->dev); c->dev = NULL; }
    free(c);
}

uint32_t fletch_win_width(uint64_t handle) { return handle ? ((FletchWinCtx *)(uintptr_t)handle)->width : 0u; }
uint32_t fletch_win_height(uint64_t handle) { return handle ? ((FletchWinCtx *)(uintptr_t)handle)->height : 0u; }
int32_t fletch_win_d3d_is_active(uint64_t handle) { return handle ? ((FletchWinCtx *)(uintptr_t)handle)->d3d_ready : 0; }
int32_t fletch_win_d3d_is_warp(uint64_t handle) { return handle ? ((FletchWinCtx *)(uintptr_t)handle)->is_warp : 0; }

uint64_t fletch_win_now_ns(void) {
    LARGE_INTEGER freq, ctr;
    if (!QueryPerformanceFrequency(&freq) || freq.QuadPart <= 0) return 0u;
    if (!QueryPerformanceCounter(&ctr)) return 0u;
    uint64_t q = (uint64_t)ctr.QuadPart;
    uint64_t f = (uint64_t)freq.QuadPart;
    uint64_t sec = q / f;
    uint64_t rem = q % f;
    return sec * 1000000000ull + (rem * 1000000000ull) / f;
}

uint32_t fletch_win_poll_events(uint64_t handle, FletchWinEvent *out_events, size_t cap) {
    if (handle == 0u) return 0u;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->hwnd != NULL) {
        MSG msg;
        while (PeekMessageW(&msg, c->hwnd, 0u, 0u, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    uint64_t now_ms = GetTickCount64();
    for (DWORD ri = 0u; ri < 4u; ri++) {
        if (c->rumble_active[ri] && now_ms >= c->rumble_end_ms[ri]) {
            XINPUT_VIBRATION zv = { 0u, 0u };
            (void)XInputSetState(ri, &zv);
            c->rumble_active[ri] = 0u;
            c->rumble_end_ms[ri] = 0u;
        }
    }
    if (out_events == NULL || cap == 0u) return 0u;
    uint32_t n = 0u;
    while (c->ev_count > 0u && (size_t)n < cap) {
        out_events[n] = c->events[c->ev_head];
        c->ev_head = (c->ev_head + 1u) % FLETCH_WIN_EV_CAP;
        c->ev_count -= 1u;
        n += 1u;
    }
    return n;
}

int32_t fletch_win_set_gamepad_vibration(uint64_t handle, uint32_t pad, float left_motor, float right_motor, float duration_sec) {
    if (handle == 0u || pad >= 4u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    float lm = isfinite(left_motor) ? (left_motor < 0.0f ? 0.0f : (left_motor > 1.0f ? 1.0f : left_motor)) : 0.0f;
    float rm = isfinite(right_motor) ? (right_motor < 0.0f ? 0.0f : (right_motor > 1.0f ? 1.0f : right_motor)) : 0.0f;
    float dur = isfinite(duration_sec) ? (duration_sec < 0.0f ? 0.0f : (duration_sec > 60.0f ? 60.0f : duration_sec)) : 0.0f;
    XINPUT_VIBRATION vib;
    if (dur <= 0.0f || (lm == 0.0f && rm == 0.0f)) {
        vib.wLeftMotorSpeed = 0u;
        vib.wRightMotorSpeed = 0u;
        DWORD rc = XInputSetState((DWORD)pad, &vib);
        c->rumble_active[pad] = 0u;
        c->rumble_end_ms[pad] = 0u;
        return rc == ERROR_SUCCESS ? 1 : 0;
    }
    vib.wLeftMotorSpeed = (WORD)(lm * 65535.0f + 0.5f);
    vib.wRightMotorSpeed = (WORD)(rm * 65535.0f + 0.5f);
    if (XInputSetState((DWORD)pad, &vib) != ERROR_SUCCESS) {
        return 0;
    }
    c->rumble_active[pad] = 1u;
    c->rumble_end_ms[pad] = GetTickCount64() + (uint64_t)((double)dur * 1000.0);
    return 1;
}

uint32_t fletch_win_poll_gamepads(FletchWinGamepad *out_pads, size_t cap) {
    if (out_pads == NULL || cap == 0u) return 0u;
    size_t max_p = cap < 4u ? cap : 4u;
    memset(out_pads, 0, max_p * sizeof(FletchWinGamepad));
    uint32_t count = 0u;
    for (DWORD i = 0u; i < (DWORD)max_p; i++) {
        XINPUT_STATE st;
        memset(&st, 0, sizeof(st));
        if (XInputGetState(i, &st) == ERROR_SUCCESS) {
            FletchWinGamepad *dst = &out_pads[i];
            dst->connected = 1u;
            memcpy(dst->name, "XInput", 6u);
            WORD b = st.Gamepad.wButtons;
            dst->buttons[0] = (b & XINPUT_GAMEPAD_A) ? 1u : 0u;
            dst->buttons[1] = (b & XINPUT_GAMEPAD_B) ? 1u : 0u;
            dst->buttons[2] = (b & XINPUT_GAMEPAD_X) ? 1u : 0u;
            dst->buttons[3] = (b & XINPUT_GAMEPAD_Y) ? 1u : 0u;
            dst->buttons[4] = (b & XINPUT_GAMEPAD_LEFT_SHOULDER) ? 1u : 0u;
            dst->buttons[5] = (b & XINPUT_GAMEPAD_RIGHT_SHOULDER) ? 1u : 0u;
            dst->buttons[6] = (b & XINPUT_GAMEPAD_BACK) ? 1u : 0u;
            dst->buttons[7] = (b & XINPUT_GAMEPAD_START) ? 1u : 0u;
            dst->buttons[8] = 0u;
            dst->buttons[9] = (b & XINPUT_GAMEPAD_LEFT_THUMB) ? 1u : 0u;
            dst->buttons[10] = (b & XINPUT_GAMEPAD_RIGHT_THUMB) ? 1u : 0u;
            dst->buttons[11] = (b & XINPUT_GAMEPAD_DPAD_UP) ? 1u : 0u;
            dst->buttons[12] = (b & XINPUT_GAMEPAD_DPAD_RIGHT) ? 1u : 0u;
            dst->buttons[13] = (b & XINPUT_GAMEPAD_DPAD_DOWN) ? 1u : 0u;
            dst->buttons[14] = (b & XINPUT_GAMEPAD_DPAD_LEFT) ? 1u : 0u;
            dst->axes[0] = (float)st.Gamepad.sThumbLX / 32767.0f;
            dst->axes[1] = -(float)st.Gamepad.sThumbLY / 32767.0f;
            dst->axes[2] = (float)st.Gamepad.sThumbRX / 32767.0f;
            dst->axes[3] = -(float)st.Gamepad.sThumbRY / 32767.0f;
            dst->axes[4] = (float)st.Gamepad.bLeftTrigger / 255.0f;
            dst->axes[5] = (float)st.Gamepad.bRightTrigger / 255.0f;
            count += 1u;
        }
    }
    return count;
}

static uint8_t win_aniso_bucket(uint32_t max_aniso) {
    if (max_aniso >= 16u) return 4u;
    if (max_aniso >= 8u) return 3u;
    if (max_aniso >= 4u) return 2u;
    if (max_aniso >= 2u) return 1u;
    return 0u;
}

static ID3D11SamplerState *win_tex_sampler(FletchWinCtx *c, const FletchWinTexSlot *ts) {
    uint32_t fi = ts->filter <= 2u ? (uint32_t)ts->filter : 1u;
    uint32_t ai = ts->aniso <= 4u ? (uint32_t)ts->aniso : 0u;
    return c->samplers[fi * 10u + (uint32_t)(ts->wrap & 1u) * 5u + ai];
}

static uint64_t win_tex_create_impl(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len, int32_t is_srgb) {
    if (handle == 0u || w == 0u || h == 0u || rgba == NULL) return 0u;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if ((size_t)w > SIZE_MAX / 4u || (size_t)h > SIZE_MAX / 4u / (size_t)w) return 0u;
    size_t need = (size_t)w * (size_t)h * 4u;
    if ((uint64_t)w > UINT32_MAX / 4u || (uint64_t)need > UINT32_MAX) return 0u;
    if (!c->d3d_ready || len < need) return 0u;
    uint32_t slot = win_alloc_tex_slot(c);
    if (slot == UINT32_MAX) return 0u;
    FletchWinTexSlot *s = &c->tex[slot];
    D3D11_TEXTURE2D_DESC td;
    memset(&td, 0, sizeof(td));
    td.Width = w;
    td.Height = h;
    td.MipLevels = 1u;
    td.ArraySize = 1u;
    td.Format = is_srgb ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1u;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA init_d;
    init_d.pSysMem = rgba;
    init_d.SysMemPitch = w * 4u;
    init_d.SysMemSlicePitch = (UINT)need;
    if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &td, &init_d, &s->tex))) {
        win_reclaim_tex_slot(c, slot);
        return 0u;
    }
    if (!win_check_hr(c, ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)s->tex, NULL, &s->srv))) {
        ID3D11Texture2D_Release(s->tex); s->tex = NULL;
        win_reclaim_tex_slot(c, slot);
        return 0u;
    }
    s->width = w; s->height = h; s->filter = 0u; s->wrap = 0u; s->aniso = 0u; s->is_srgb = is_srgb ? 1u : 0u; s->mip_levels = 1u; s->is_compressed = 0u; s->alive = 1u;
    return (uint64_t)slot | ((uint64_t)s->gen << 32u);
}

uint64_t fletch_win_tex_create(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len) {
    return win_tex_create_impl(handle, w, h, rgba, len, 0);
}

uint64_t fletch_win_tex_create_srgb(uint64_t handle, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len) {
    return win_tex_create_impl(handle, w, h, rgba, len, 1);
}

static DXGI_FORMAT win_compressed_fmt(uint32_t fmt) {
    switch (fmt) {
        case 0u: return DXGI_FORMAT_R8G8B8A8_UNORM;
        case 1u: return DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        case 2u: return DXGI_FORMAT_BC3_UNORM;
        case 3u: return DXGI_FORMAT_BC3_UNORM_SRGB;
        case 4u: return DXGI_FORMAT_BC7_UNORM;
        case 5u: return DXGI_FORMAT_BC7_UNORM_SRGB;
        default: return DXGI_FORMAT_UNKNOWN;
    }
}

int32_t fletch_win_supports_compressed_texture(uint64_t handle, uint32_t fmt) {
    if (handle == 0u || fmt > 5u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || c->dev == NULL) return 0;
    DXGI_FORMAT df = win_compressed_fmt(fmt);
    if (df == DXGI_FORMAT_UNKNOWN) return 0;
    UINT sup = 0u;
    if (FAILED(ID3D11Device_CheckFormatSupport(c->dev, df, &sup))) return 0;
    return ((sup & D3D11_FORMAT_SUPPORT_TEXTURE2D) && (sup & D3D11_FORMAT_SUPPORT_SHADER_SAMPLE)) ? 1 : 0;
}

uint64_t fletch_win_tex_create_compressed(uint64_t handle, uint32_t w, uint32_t h, uint32_t fmt, uint32_t mip_count, const uint8_t *mip_bytes, size_t total_len, const uint64_t *mip_offsets, size_t offsets_len, const uint64_t *mip_sizes, size_t sizes_len) {
    if (handle == 0u || w == 0u || h == 0u || w > 16384u || h > 16384u || fmt > 5u) return 0u;
    if (mip_count == 0u || mip_count > 16u || mip_bytes == NULL || mip_offsets == NULL || mip_sizes == NULL) return 0u;
    uint32_t max_dim = w > h ? w : h;
    uint32_t max_mips = 1u;
    while (max_dim > 1u) { max_dim >>= 1u; max_mips += 1u; }
    if (mip_count > max_mips) return 0u;
    if (offsets_len < (size_t)mip_count || sizes_len < (size_t)mip_count) return 0u;
    if (!fletch_win_supports_compressed_texture(handle, fmt)) return 0u;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0u;
    uint32_t is_blk = (fmt >= 2u && fmt <= 5u) ? 1u : 0u;
    if (is_blk && (((w & 3u) != 0u) || ((h & 3u) != 0u))) return 0u;
    DXGI_FORMAT df = win_compressed_fmt(fmt);
    if (df == DXGI_FORMAT_UNKNOWN) return 0u;
    D3D11_SUBRESOURCE_DATA init_d[16];
    memset(init_d, 0, sizeof(init_d));
    for (uint32_t lv = 0u; lv < mip_count; lv++) {
        uint32_t mw = (w >> lv) > 0u ? (w >> lv) : 1u;
        uint32_t mh = (h >> lv) > 0u ? (h >> lv) : 1u;
        size_t bx = (size_t)((mw + 3u) / 4u);
        size_t by = (size_t)((mh + 3u) / 4u);
        size_t pitch = is_blk ? bx * 16u : (size_t)mw * 4u;
        size_t need = is_blk ? bx * by * 16u : (size_t)mw * (size_t)mh * 4u;
        uint64_t off = mip_offsets[lv];
        uint64_t sz = mip_sizes[lv];
        if (off > (uint64_t)total_len || sz > (uint64_t)total_len - off || sz < (uint64_t)need) return 0u;
        if ((uint64_t)pitch > UINT32_MAX || (uint64_t)need > UINT32_MAX) return 0u;
        init_d[lv].pSysMem = mip_bytes + (size_t)off;
        init_d[lv].SysMemPitch = (UINT)pitch;
        init_d[lv].SysMemSlicePitch = (UINT)need;
    }
    uint32_t slot = win_alloc_tex_slot(c);
    if (slot == UINT32_MAX) return 0u;
    FletchWinTexSlot *s = &c->tex[slot];
    D3D11_TEXTURE2D_DESC td;
    memset(&td, 0, sizeof(td));
    td.Width = w;
    td.Height = h;
    td.MipLevels = mip_count;
    td.ArraySize = 1u;
    td.Format = df;
    td.SampleDesc.Count = 1u;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &td, init_d, &s->tex))) {
        win_reclaim_tex_slot(c, slot);
        return 0u;
    }
    if (!win_check_hr(c, ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)s->tex, NULL, &s->srv))) {
        ID3D11Texture2D_Release(s->tex); s->tex = NULL;
        win_reclaim_tex_slot(c, slot);
        return 0u;
    }
    s->width = w; s->height = h; s->filter = 0u; s->wrap = 0u; s->aniso = 0u; s->is_srgb = (fmt == 1u || fmt == 3u || fmt == 5u) ? 1u : 0u;
    s->mip_levels = (uint8_t)mip_count; s->is_compressed = (uint8_t)is_blk; s->alive = 1u;
    return (uint64_t)slot | ((uint64_t)s->gen << 32u);
}

int32_t fletch_win_tex_update(uint64_t handle, uint32_t slot, uint32_t gen, const uint8_t *rgba, size_t len) {
    if (handle == 0u || gen == 0u || rgba == NULL) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->tex_len) return 0;
    FletchWinTexSlot *s = &c->tex[slot];
    if (!s->alive || s->gen != gen || s->rt_owned || s->is_depth || s->is_compressed || s->tex == NULL || len < (size_t)s->width * (size_t)s->height * 4u) return 0;
    ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)s->tex, 0u, NULL, rgba, s->width * 4u, 0u);
    if (s->mip_levels > 1u && s->srv != NULL) ID3D11DeviceContext_GenerateMips(c->ic, s->srv);
    return 1;
}

int32_t fletch_win_tex_update_rec(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint8_t *rgba, size_t len) {
    if (handle == 0u || gen == 0u || rgba == NULL || w == 0u || h == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->tex_len) return 0;
    FletchWinTexSlot *s = &c->tex[slot];
    if (!s->alive || s->gen != gen || s->rt_owned || s->is_depth || s->is_compressed || s->tex == NULL || x > s->width || w > s->width - x || y > s->height || h > s->height - y) return 0;
    if ((size_t)w > SIZE_MAX / 4u || (size_t)h > SIZE_MAX / 4u / (size_t)w || len < (size_t)w * (size_t)h * 4u) return 0;
    D3D11_BOX box;
    box.left = x; box.top = y; box.front = 0u;
    box.right = x + w; box.bottom = y + h; box.back = 1u;
    ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)s->tex, 0u, &box, rgba, w * 4u, 0u);
    if (s->mip_levels > 1u && s->srv != NULL) ID3D11DeviceContext_GenerateMips(c->ic, s->srv);
    return 1;
}

void fletch_win_tex_set_filter(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t filter) {
    if (handle == 0u || gen == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->tex_len) return;
    FletchWinTexSlot *s = &c->tex[slot];
    if (s->alive && s->gen == gen && !s->is_depth) s->filter = (uint8_t)(filter <= 2u ? filter : 1u);
}

int32_t fletch_win_tex_gen_mipmaps(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->tex_len) return 0;
    FletchWinTexSlot *s = &c->tex[slot];
    if (!s->alive || s->gen != gen || s->tex == NULL || s->rt_owned || s->is_depth) return 0;
    if (s->is_compressed) return (s->mip_levels > 1u) ? 1 : 0;
    if (s->width <= 1u && s->height <= 1u) return 1;
    D3D11_TEXTURE2D_DESC td;
    memset(&td, 0, sizeof(td));
    td.Width = s->width;
    td.Height = s->height;
    td.MipLevels = 0u;
    td.ArraySize = 1u;
    td.Format = s->is_srgb ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1u;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    td.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
    ID3D11Texture2D *new_tex = NULL;
    if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &td, NULL, &new_tex))) return 0;
    ID3D11DeviceContext_CopySubresourceRegion(c->ic, (ID3D11Resource *)new_tex, 0u, 0u, 0u, 0u, (ID3D11Resource *)s->tex, 0u, NULL);
    ID3D11ShaderResourceView *new_srv = NULL;
    if (!win_check_hr(c, ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)new_tex, NULL, &new_srv))) {
        ID3D11Texture2D_Release(new_tex);
        return 0;
    }
    ID3D11DeviceContext_GenerateMips(c->ic, new_srv);
    ID3D11ShaderResourceView *null_srv = NULL;
    ID3D11DeviceContext_PSSetShaderResources(c->ic, 0u, 1u, &null_srv);
    if (s->srv != NULL) ID3D11ShaderResourceView_Release(s->srv);
    ID3D11Texture2D_Release(s->tex);
    s->tex = new_tex;
    s->srv = new_srv;
    {
        uint32_t max_dim = s->width > s->height ? s->width : s->height;
        uint8_t mips = 1u;
        while (max_dim > 1u && mips < 255u) { max_dim >>= 1u; mips += 1u; }
        s->mip_levels = mips;
    }
    return 1;
}

void fletch_win_tex_set_wrap(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t wrap) {
    if (handle == 0u || gen == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->tex_len) return;
    FletchWinTexSlot *s = &c->tex[slot];
    if (s->alive && s->gen == gen) s->wrap = (uint8_t)(wrap ? 1u : 0u);
}

void fletch_win_tex_set_anisotropy(uint64_t handle, uint32_t slot, uint32_t gen, uint32_t max_anisotropy) {
    if (handle == 0u || gen == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->tex_len) return;
    FletchWinTexSlot *s = &c->tex[slot];
    if (s->alive && s->gen == gen && !s->is_depth) s->aniso = win_aniso_bucket(max_anisotropy);
}

static int32_t win_tex_destroy_internal(uint64_t handle, uint32_t slot, uint32_t gen, int32_t allow_rt_owned) {
    if (handle == 0u || gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->tex_len) return 0;
    FletchWinTexSlot *s = &c->tex[slot];
    if (!s->alive || s->gen != gen || (!allow_rt_owned && s->rt_owned)) return 0;
    ID3D11ShaderResourceView *null_srv = NULL;
    ID3D11DeviceContext_PSSetShaderResources(c->ic, 0u, 1u, &null_srv);
    if (s->srv != NULL) { ID3D11ShaderResourceView_Release(s->srv); s->srv = NULL; }
    if (s->tex != NULL) { ID3D11Texture2D_Release(s->tex); s->tex = NULL; }
    s->mip_levels = 0u;
    s->alive = 0u;
    s->rt_owned = 0u;
    s->is_depth = 0u;
    s->gen = (s->gen == 0xFFFFFFFFu) ? 1u : s->gen + 1u;
    if (c->tex_free_len == c->tex_free_cap) {
        size_t nc = c->tex_free_cap == 0u ? 16u : c->tex_free_cap * 2u;
        uint32_t *nf = (uint32_t *)realloc(c->tex_free, nc * sizeof(uint32_t));
        if (nf != NULL) { c->tex_free = nf; c->tex_free_cap = nc; }
    }
    if (c->tex_free_len < c->tex_free_cap) c->tex_free[c->tex_free_len++] = slot;
    return 1;
}

int32_t fletch_win_tex_destroy(uint64_t handle, uint32_t slot, uint32_t gen) {
    return win_tex_destroy_internal(handle, slot, gen, 0);
}

int32_t fletch_win_tex_valid(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->tex_len) return 0;
    return (c->tex[slot].alive && c->tex[slot].gen == gen) ? 1 : 0;
}

uint64_t fletch_win_rt_create(uint64_t handle, uint32_t w, uint32_t h) {
    return fletch_win_rt_create_ex(handle, w, h, 1u, 0);
}

uint64_t fletch_win_rt_create_msaa(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples) {
    return fletch_win_rt_create_ex(handle, w, h, samples, 0);
}

uint64_t fletch_win_rt_create_ex(uint64_t handle, uint32_t w, uint32_t h, uint32_t samples, int32_t hdr) {
    if (handle == 0u || w == 0u || h == 0u) return 0u;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0u;
    int use_hdr = (hdr != 0);
    DXGI_FORMAT color_fmt = use_hdr ? DXGI_FORMAT_R16G16B16A16_FLOAT : DXGI_FORMAT_R8G8B8A8_UNORM;
    uint32_t msaa = (samples >= 2u && (use_hdr ? c->msaa4_hdr_supported : c->msaa4_supported)) ? 4u : 1u;
    uint32_t tslot = win_alloc_tex_slot(c);
    if (tslot == UINT32_MAX) return 0u;
    FletchWinTexSlot *ts = &c->tex[tslot];
    D3D11_TEXTURE2D_DESC td;
    memset(&td, 0, sizeof(td));
    td.Width = w; td.Height = h; td.MipLevels = 1u; td.ArraySize = 1u;
    td.Format = color_fmt; td.SampleDesc.Count = 1u;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(ID3D11Device_CreateTexture2D(c->dev, &td, NULL, &ts->tex))) {
        win_reclaim_tex_slot(c, tslot);
        return 0u;
    }
    if (FAILED(ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)ts->tex, NULL, &ts->srv))) {
        ID3D11Texture2D_Release(ts->tex); ts->tex = NULL;
        win_reclaim_tex_slot(c, tslot);
        return 0u;
    }
    ts->width = w; ts->height = h; ts->filter = use_hdr ? 1u : 0u; ts->wrap = 0u; ts->aniso = 0u; ts->is_srgb = 0u; ts->mip_levels = 1u; ts->rt_owned = 1u; ts->is_depth = 0u; ts->alive = 1u;

    uint32_t dslot = win_alloc_tex_slot(c);
    if (dslot == UINT32_MAX) {
        (void)win_tex_destroy_internal(handle, tslot, c->tex[tslot].gen, 1);
        return 0u;
    }
    FletchWinTexSlot *ds = &c->tex[dslot];
    D3D11_TEXTURE2D_DESC dd;
    memset(&dd, 0, sizeof(dd));
    dd.Width = w; dd.Height = h; dd.MipLevels = 1u; dd.ArraySize = 1u;
    dd.Format = DXGI_FORMAT_R32_TYPELESS; dd.SampleDesc.Count = 1u;
    dd.Usage = D3D11_USAGE_DEFAULT;
    dd.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &dd, NULL, &ds->tex))) {
        win_reclaim_tex_slot(c, dslot);
        (void)win_tex_destroy_internal(handle, tslot, c->tex[tslot].gen, 1);
        return 0u;
    }
    D3D11_SHADER_RESOURCE_VIEW_DESC dsrvd;
    memset(&dsrvd, 0, sizeof(dsrvd));
    dsrvd.Format = DXGI_FORMAT_R32_FLOAT;
    dsrvd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    dsrvd.Texture2D.MipLevels = 1u;
    if (!win_check_hr(c, ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)ds->tex, &dsrvd, &ds->srv))) {
        ID3D11Texture2D_Release(ds->tex); ds->tex = NULL;
        win_reclaim_tex_slot(c, dslot);
        (void)win_tex_destroy_internal(handle, tslot, c->tex[tslot].gen, 1);
        return 0u;
    }
    ds->width = w; ds->height = h; ds->filter = 0u; ds->wrap = 0u; ds->aniso = 0u; ds->is_srgb = 0u; ds->mip_levels = 1u; ds->rt_owned = 1u; ds->is_depth = 1u; ds->alive = 1u;

    uint32_t rslot = 0u;
    if (c->rt_free_len > 0u) {
        rslot = c->rt_free[--c->rt_free_len];
    } else {
        if (c->rt_len == c->rt_cap) {
            size_t nc = c->rt_cap == 0u ? 8u : c->rt_cap * 2u;
            FletchWinRtSlot *nr = (FletchWinRtSlot *)realloc(c->rt, nc * sizeof(FletchWinRtSlot));
            if (nr == NULL) {
                (void)win_tex_destroy_internal(handle, dslot, c->tex[dslot].gen, 1);
                (void)win_tex_destroy_internal(handle, tslot, c->tex[tslot].gen, 1);
                return 0u;
            }
            memset(nr + c->rt_cap, 0, (nc - c->rt_cap) * sizeof(FletchWinRtSlot));
            c->rt = nr; c->rt_cap = nc;
        }
        rslot = (uint32_t)c->rt_len++;
        c->rt[rslot].gen = 1u;
    }
    ts = &c->tex[tslot];
    ds = &c->tex[dslot];
    FletchWinRtSlot *rt = &c->rt[rslot];
    rt->tex_slot = tslot; rt->tex_gen = ts->gen;
    rt->depth_tex_slot = dslot; rt->depth_tex_gen = ds->gen;
    rt->hdr = use_hdr ? 1u : 0u;
    rt->width = w; rt->height = h;
    rt->msaa_samples = 1u;
    rt->depth_tex = ds->tex;
    rt->msaa_depth_srv = NULL;
    if (!win_check_hr(c, ID3D11Device_CreateRenderTargetView(c->dev, (ID3D11Resource *)ts->tex, NULL, &rt->rtv))) {
        rt->depth_tex = NULL; rt->depth_tex_gen = 0u;
        (void)win_tex_destroy_internal(handle, dslot, ds->gen, 1);
        (void)win_tex_destroy_internal(handle, tslot, ts->gen, 1);
        win_reclaim_rt_slot(c, rslot);
        return 0u;
    }
    D3D11_DEPTH_STENCIL_VIEW_DESC dsvd;
    memset(&dsvd, 0, sizeof(dsvd));
    dsvd.Format = DXGI_FORMAT_D32_FLOAT;
    dsvd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    if (!win_check_hr(c, ID3D11Device_CreateDepthStencilView(c->dev, (ID3D11Resource *)ds->tex, &dsvd, &rt->dsv))) {
        ID3D11RenderTargetView_Release(rt->rtv); rt->rtv = NULL;
        rt->depth_tex = NULL; rt->depth_tex_gen = 0u;
        (void)win_tex_destroy_internal(handle, dslot, ds->gen, 1);
        (void)win_tex_destroy_internal(handle, tslot, ts->gen, 1);
        win_reclaim_rt_slot(c, rslot);
        return 0u;
    }
    if (msaa > 1u) {
        D3D11_TEXTURE2D_DESC md;
        memset(&md, 0, sizeof(md));
        md.Width = w; md.Height = h; md.MipLevels = 1u; md.ArraySize = 1u;
        md.Format = color_fmt; md.SampleDesc.Count = 4u; md.SampleDesc.Quality = c->msaa4_quality;
        md.Usage = D3D11_USAGE_DEFAULT; md.BindFlags = D3D11_BIND_RENDER_TARGET;
        D3D11_TEXTURE2D_DESC mdd = md;
        mdd.Format = DXGI_FORMAT_R32_TYPELESS; mdd.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
        D3D11_DEPTH_STENCIL_VIEW_DESC mdsvd;
        memset(&mdsvd, 0, sizeof(mdsvd));
        mdsvd.Format = DXGI_FORMAT_D32_FLOAT;
        mdsvd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2DMS;
        D3D11_SHADER_RESOURCE_VIEW_DESC mdsrvd;
        memset(&mdsrvd, 0, sizeof(mdsrvd));
        mdsrvd.Format = DXGI_FORMAT_R32_FLOAT;
        mdsrvd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DMS;
        if (win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &md, NULL, &rt->msaa_color_tex)) &&
            win_check_hr(c, ID3D11Device_CreateRenderTargetView(c->dev, (ID3D11Resource *)rt->msaa_color_tex, NULL, &rt->msaa_rtv)) &&
            win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &mdd, NULL, &rt->msaa_depth_tex)) &&
            win_check_hr(c, ID3D11Device_CreateDepthStencilView(c->dev, (ID3D11Resource *)rt->msaa_depth_tex, &mdsvd, &rt->msaa_dsv)) &&
            win_check_hr(c, ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)rt->msaa_depth_tex, &mdsrvd, &rt->msaa_depth_srv))) {
            rt->msaa_samples = 4u;
        } else {
            if (rt->msaa_depth_srv != NULL) { ID3D11ShaderResourceView_Release(rt->msaa_depth_srv); rt->msaa_depth_srv = NULL; }
            if (rt->msaa_dsv != NULL) { ID3D11DepthStencilView_Release(rt->msaa_dsv); rt->msaa_dsv = NULL; }
            if (rt->msaa_depth_tex != NULL) { ID3D11Texture2D_Release(rt->msaa_depth_tex); rt->msaa_depth_tex = NULL; }
            if (rt->msaa_rtv != NULL) { ID3D11RenderTargetView_Release(rt->msaa_rtv); rt->msaa_rtv = NULL; }
            if (rt->msaa_color_tex != NULL) { ID3D11Texture2D_Release(rt->msaa_color_tex); rt->msaa_color_tex = NULL; }
            rt->msaa_samples = 1u;
        }
    }
    rt->alive = 1u;
    return (uint64_t)rslot | ((uint64_t)rt->gen << 32u);
}

uint64_t fletch_win_rt_depth_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0u;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || rt_slot >= c->rt_len) return 0u;
    FletchWinRtSlot *rt = &c->rt[rt_slot];
    if (!rt->alive || rt->gen != rt_gen || rt->depth_tex_gen == 0u) return 0u;
    return (uint64_t)rt->depth_tex_slot | ((uint64_t)rt->depth_tex_gen << 32u);
}

uint64_t fletch_win_rt_tex_packed(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0u;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || rt_slot >= c->rt_len) return 0u;
    FletchWinRtSlot *rt = &c->rt[rt_slot];
    if (!rt->alive || rt->gen != rt_gen) return 0u;
    return (uint64_t)rt->tex_slot | ((uint64_t)rt->tex_gen << 32u);
}

int32_t fletch_win_rt_destroy(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || rt_slot >= c->rt_len) return 0;
    FletchWinRtSlot *rt = &c->rt[rt_slot];
    if (!rt->alive || rt->gen != rt_gen) return 0;
    for (int32_t si = 0; si < c->rt_depth; si++) {
        if (c->rt_stack[si] == (int32_t)rt_slot) return 0;
    }
    ID3D11DeviceContext_OMSetRenderTargets(c->ic, 0u, NULL, NULL);
    win_unbind_ps_srvs(c);
    if (rt->msaa_depth_srv != NULL) { ID3D11ShaderResourceView_Release(rt->msaa_depth_srv); rt->msaa_depth_srv = NULL; }
    if (rt->msaa_dsv != NULL) { ID3D11DepthStencilView_Release(rt->msaa_dsv); rt->msaa_dsv = NULL; }
    if (rt->msaa_depth_tex != NULL) { ID3D11Texture2D_Release(rt->msaa_depth_tex); rt->msaa_depth_tex = NULL; }
    if (rt->msaa_rtv != NULL) { ID3D11RenderTargetView_Release(rt->msaa_rtv); rt->msaa_rtv = NULL; }
    if (rt->msaa_color_tex != NULL) { ID3D11Texture2D_Release(rt->msaa_color_tex); rt->msaa_color_tex = NULL; }
    rt->msaa_samples = 1u;
    if (rt->dsv != NULL) { ID3D11DepthStencilView_Release(rt->dsv); rt->dsv = NULL; }
    if (rt->depth_tex_gen != 0u) {
        rt->depth_tex = NULL;
        (void)win_tex_destroy_internal(handle, rt->depth_tex_slot, rt->depth_tex_gen, 1);
    } else if (rt->depth_tex != NULL) {
        ID3D11Texture2D_Release(rt->depth_tex);
        rt->depth_tex = NULL;
    }
    rt->depth_tex_slot = 0u;
    rt->depth_tex_gen = 0u;
    rt->hdr = 0u;
    if (rt->rtv != NULL) { ID3D11RenderTargetView_Release(rt->rtv); rt->rtv = NULL; }
    (void)win_tex_destroy_internal(handle, rt->tex_slot, rt->tex_gen, 1);
    rt->alive = 0u;
    rt->gen = (rt->gen == 0xFFFFFFFFu) ? 1u : rt->gen + 1u;
    if (c->rt_free_len == c->rt_free_cap) {
        size_t nc = c->rt_free_cap == 0u ? 8u : c->rt_free_cap * 2u;
        uint32_t *nf = (uint32_t *)realloc(c->rt_free, nc * sizeof(uint32_t));
        if (nf != NULL) { c->rt_free = nf; c->rt_free_cap = nc; }
    }
    if (c->rt_free_len < c->rt_free_cap) c->rt_free[c->rt_free_len++] = rt_slot;
    return 1;
}

int32_t fletch_win_rt_valid(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || rt_slot >= c->rt_len) return 0;
    return (c->rt[rt_slot].alive && c->rt[rt_slot].gen == rt_gen) ? 1 : 0;
}

int32_t fletch_win_rt_copy_depth(uint64_t handle, uint32_t src_slot, uint32_t src_gen, uint32_t dst_slot, uint32_t dst_gen) {
    if (handle == 0u || src_gen == 0u || dst_gen == 0u || src_slot == dst_slot) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || src_slot >= c->rt_len || dst_slot >= c->rt_len) return 0;
    FletchWinRtSlot *src = &c->rt[src_slot];
    FletchWinRtSlot *dst = &c->rt[dst_slot];
    if (!src->alive || src->gen != src_gen || !dst->alive || dst->gen != dst_gen) return 0;
    if (src->width == 0u || src->height == 0u || src->width != dst->width || src->height != dst->height) return 0;
    for (int32_t si = 0; si < c->rt_depth; si++) {
        if (c->rt_stack[si] == (int32_t)src_slot || c->rt_stack[si] == (int32_t)dst_slot) return 0;
    }
    if (src->depth_tex == NULL || dst->depth_tex == NULL) return 0;
    if (dst->msaa_samples > 1u) return 0;
    ID3D11DeviceContext_OMSetRenderTargets(c->ic, 0u, NULL, NULL);
    win_unbind_ps_srvs(c);
    ID3D11DeviceContext_CopyResource(c->ic, (ID3D11Resource *)dst->depth_tex, (ID3D11Resource *)src->depth_tex);
    return 1;
}

int32_t fletch_win_rt_begin(uint64_t handle, uint32_t rt_slot, uint32_t rt_gen) {
    if (handle == 0u || rt_gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || c->rt_depth >= 4 || rt_slot >= c->rt_len) return 0;
    FletchWinRtSlot *rt = &c->rt[rt_slot];
    if (!rt->alive || rt->gen != rt_gen) return 0;
    win_unbind_ps_srvs(c);
    c->rt_stack[c->rt_depth++] = (int32_t)rt_slot;
    return 1;
}

int32_t fletch_win_rt_end(uint64_t handle) {
    if (handle == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->rt_depth <= 0) return 0;
    if (!c->d3d_ready) {
        c->rt_depth--;
        return 0;
    }
    ID3D11DeviceContext_OMSetRenderTargets(c->ic, 0u, NULL, NULL);
    win_unbind_ps_srvs(c);
    int32_t rt_i = c->rt_stack[--c->rt_depth];
    FletchWinRtSlot *rt = &c->rt[rt_i];
    if (rt->msaa_samples > 1u && rt->msaa_color_tex != NULL &&
        rt->tex_slot < c->tex_len && c->tex[rt->tex_slot].alive &&
        c->tex[rt->tex_slot].gen == rt->tex_gen && c->tex[rt->tex_slot].tex != NULL) {
        ID3D11DeviceContext_ResolveSubresource(
            c->ic,
            (ID3D11Resource *)c->tex[rt->tex_slot].tex,
            0u,
            (ID3D11Resource *)rt->msaa_color_tex,
            0u,
            rt->hdr ? DXGI_FORMAT_R16G16B16A16_FLOAT : DXGI_FORMAT_R8G8B8A8_UNORM
        );
        if (rt->msaa_depth_srv != NULL && rt->dsv != NULL && c->ps_depth_res != NULL && c->ds_depth_res != NULL && c->vs_sky != NULL) {
            D3D11_VIEWPORT vp;
            vp.TopLeftX = 0.0f; vp.TopLeftY = 0.0f; vp.Width = (float)rt->width; vp.Height = (float)rt->height;
            vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;
            D3D11_RECT sc;
            sc.left = 0; sc.top = 0; sc.right = (LONG)rt->width; sc.bottom = (LONG)rt->height;
            ID3D11DeviceContext_OMSetRenderTargets(c->ic, 0u, NULL, rt->dsv);
            ID3D11DeviceContext_RSSetViewports(c->ic, 1u, &vp);
            ID3D11DeviceContext_RSSetScissorRects(c->ic, 1u, &sc);
            ID3D11DeviceContext_RSSetState(c->ic, c->rs);
            ID3D11DeviceContext_OMSetDepthStencilState(c->ic, c->ds_depth_res, 0u);
            ID3D11DeviceContext_IASetInputLayout(c->ic, NULL);
            ID3D11DeviceContext_IASetPrimitiveTopology(c->ic, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            ID3D11DeviceContext_VSSetShader(c->ic, c->vs_sky, NULL, 0u);
            ID3D11DeviceContext_PSSetShader(c->ic, c->ps_depth_res, NULL, 0u);
            ID3D11DeviceContext_PSSetShaderResources(c->ic, 0u, 1u, &rt->msaa_depth_srv);
            ID3D11DeviceContext_Draw(c->ic, 3u, 0u);
            ID3D11ShaderResourceView *null_srv = NULL;
            ID3D11DeviceContext_PSSetShaderResources(c->ic, 0u, 1u, &null_srv);
            ID3D11DeviceContext_OMSetRenderTargets(c->ic, 0u, NULL, NULL);
        }
    }
    return 1;
}

void fletch_win_rt_pop_discard(uint64_t handle) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->rt_depth > 0) {
        c->rt_depth--;
    }
}

void fletch_win_set_blend_mode(uint64_t handle, uint32_t mode) {
    if (handle == 0u) return;
    ((FletchWinCtx *)(uintptr_t)handle)->blend_mode = mode < 4u ? mode : 0u;
}

void fletch_win_set_render_state_3d(uint64_t handle, uint32_t depth_test, uint32_t depth_write, uint32_t cull_mode) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    c->depth_test_3d = (depth_test <= 2u) ? depth_test : 0u;
    c->depth_write_3d = (depth_write != 0u) ? 1u : 0u;
    c->cull_mode_3d = (cull_mode <= 2u) ? cull_mode : 0u;
}

void fletch_win_set_scissor(uint64_t handle, int32_t enabled, int32_t x, int32_t y, int32_t w, int32_t h) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    c->scissor_enabled = enabled ? 1 : 0;
    c->scissor_x = x; c->scissor_y = y; c->scissor_w = w; c->scissor_h = h;
}

void fletch_win_set_cursor_visible(uint64_t handle, int32_t visible) {
    int32_t hide = visible ? 0 : 1;
    if (handle == 0u) { ShowCursor(visible ? TRUE : FALSE); return; }
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->cursor_hidden == hide) return;
    c->cursor_hidden = hide;
    ShowCursor(visible ? TRUE : FALSE);
}

void fletch_win_set_cursor_locked(uint64_t handle, int32_t locked) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    c->cursor_locked = locked ? 1 : 0;
    if (locked && c->hwnd != NULL && !c->offscreen) {
        RECT cr;
        if (GetClientRect(c->hwnd, &cr)) {
            POINT tl = { cr.left, cr.top };
            POINT br = { cr.right, cr.bottom };
            ClientToScreen(c->hwnd, &tl);
            ClientToScreen(c->hwnd, &br);
            RECT sr = { tl.x, tl.y, br.x, br.y };
            ClipCursor(&sr);
        }
        fletch_win_set_cursor_visible(handle, 0);
    } else {
        ClipCursor(NULL);
        fletch_win_set_cursor_visible(handle, 1);
    }
}

static float fletch_win_query_dpi_scale(HWND hwnd) {
    typedef UINT (WINAPI *GetDpiForWindowFn)(HWND);
    static GetDpiForWindowFn pGetDpi = NULL;
    static int probed = 0;
    if (!probed) {
        HMODULE u32 = GetModuleHandleW(L"user32.dll");
        if (u32 != NULL) {
            union { FARPROC fp; GetDpiForWindowFn fn; } u;
            u.fp = GetProcAddress(u32, "GetDpiForWindow");
            pGetDpi = u.fn;
        }
        probed = 1;
    }
    if (hwnd != NULL && pGetDpi != NULL) {
        UINT dpi = pGetDpi(hwnd);
        if (dpi >= 24u && dpi <= 768u) return (float)dpi / 96.0f;
    }
    HDC hdc = GetDC(hwnd);
    float sc = 1.0f;
    if (hdc != NULL) {
        int px = GetDeviceCaps(hdc, LOGPIXELSX);
        if (px >= 24 && px <= 768) sc = (float)px / 96.0f;
        ReleaseDC(hwnd, hdc);
    }
    return sc;
}

float fletch_win_backing_scale(uint64_t handle) {
    if (handle == 0u) return 1.0f;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->backing_scale > 0.0f) return c->backing_scale;
    return fletch_win_query_dpi_scale(c->hwnd);
}

void fletch_win_set_mouse_cursor(uint64_t handle, uint32_t cursor_id) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    LPCWSTR idc = MAKEINTRESOURCEW(32512);
    switch (cursor_id) {
        case 1u: idc = MAKEINTRESOURCEW(32649); break; /* IDC_HAND */
        case 2u: idc = MAKEINTRESOURCEW(32513); break; /* IDC_IBEAM */
        case 3u: idc = MAKEINTRESOURCEW(32515); break; /* IDC_CROSS */
        case 4u: idc = MAKEINTRESOURCEW(32644); break; /* IDC_SIZEWE */
        case 5u: idc = MAKEINTRESOURCEW(32645); break; /* IDC_SIZENS */
        case 6u: idc = MAKEINTRESOURCEW(32643); break; /* IDC_SIZENESW */
        case 7u: idc = MAKEINTRESOURCEW(32642); break; /* IDC_SIZENWSE */
        case 8u: idc = MAKEINTRESOURCEW(32649); break; /* IDC_HAND */
        case 9u: idc = MAKEINTRESOURCEW(32646); break; /* IDC_SIZEALL */
        case 10u: idc = MAKEINTRESOURCEW(32648); break; /* IDC_NO */
        default: idc = MAKEINTRESOURCEW(32512); break; /* IDC_ARROW */
    }
    c->cursor_id = cursor_id;
    c->current_cursor = LoadCursorW(NULL, idc);
    if (!c->offscreen && !c->cursor_hidden && c->current_cursor != NULL) {
        SetCursor(c->current_cursor);
    }
}

void fletch_win_set_title(uint64_t handle, const char *title) {
    if (handle == 0u || title == NULL) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->hwnd != NULL) {
        wchar_t wtitle[512];
        if (win_utf8_to_wide(title, wtitle, 512) > 0) {
            SetWindowTextW(c->hwnd, wtitle);
        }
    }
}

void fletch_win_set_size(uint64_t handle, uint32_t w, uint32_t h) {
    if (handle == 0u || w == 0u || h == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->hwnd != NULL && !c->offscreen && !c->fullscreen) {
        DWORD style = (DWORD)GetWindowLongPtrW(c->hwnd, GWL_STYLE);
        UINT dpi = (UINT)(fletch_win_backing_scale(handle) * 96.0f + 0.5f);
        RECT r = { 0, 0, (LONG)w, (LONG)h };
        fletch_win_adjust_rect_dpi(&r, style, dpi);
        SetWindowPos(
            c->hwnd, NULL, 0, 0,
            r.right - r.left, r.bottom - r.top,
            SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE
        );
    }
}

void fletch_win_toggle_fullscreen(uint64_t handle) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->hwnd == NULL) return;
    if (!c->fullscreen) {
        c->saved_style = (DWORD)GetWindowLongPtrW(c->hwnd, GWL_STYLE);
        GetWindowRect(c->hwnd, &c->saved_rect);
        MONITORINFO mi;
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(MonitorFromWindow(c->hwnd, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLongPtrW(c->hwnd, GWL_STYLE, (LONG_PTR)(c->saved_style & ~(WS_OVERLAPPEDWINDOW)));
            SetWindowPos(
                c->hwnd, HWND_TOP,
                mi.rcMonitor.left, mi.rcMonitor.top,
                mi.rcMonitor.right - mi.rcMonitor.left,
                mi.rcMonitor.bottom - mi.rcMonitor.top,
                SWP_NOOWNERZORDER | SWP_FRAMECHANGED
            );
            c->fullscreen = 1;
        }
    } else {
        SetWindowLongPtrW(c->hwnd, GWL_STYLE, (LONG_PTR)c->saved_style);
        SetWindowPos(
            c->hwnd, NULL,
            c->saved_rect.left, c->saved_rect.top,
            c->saved_rect.right - c->saved_rect.left,
            c->saved_rect.bottom - c->saved_rect.top,
            SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED
        );
        c->fullscreen = 0;
    }
}

int32_t fletch_win_clear_active(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (handle == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0;
    ID3D11RenderTargetView *rtv = NULL;
    ID3D11DepthStencilView *dsv = NULL;
    uint32_t aw = 0u, ah = 0u;
    win_active_target(c, &rtv, &dsv, &aw, &ah);
    if (rtv == NULL) return 0;
    ID3D11ShaderResourceView *null_srvs[2] = { NULL, NULL };
    ID3D11DeviceContext_PSSetShaderResources(c->ic, 0u, 2u, null_srvs);
    float rgba[4] = { (float)r / 255.0f, (float)g / 255.0f, (float)b / 255.0f, (float)a / 255.0f };
    ID3D11DeviceContext_ClearRenderTargetView(c->ic, rtv, rgba);
    if (dsv != NULL) ID3D11DeviceContext_ClearDepthStencilView(c->ic, dsv, D3D11_CLEAR_DEPTH, 1.0f, 0u);
    return 1;
}

static int win_ensure_dyn_buf(
    FletchWinCtx *c,
    ID3D11Buffer **buf,
    size_t *cap,
    size_t need,
    UINT bind_flags,
    UINT misc_flags,
    UINT struct_stride,
    int *recreated
) {
    if (recreated != NULL) *recreated = 0;
    if (need == 0u || need > (size_t)UINT_MAX) return 0;
    if (*buf != NULL && *cap >= need) return 1;
    size_t new_cap = (*cap == 0u) ? 65536u : *cap;
    if (struct_stride > 0u && new_cap < (size_t)struct_stride) new_cap = (size_t)struct_stride;
    while (new_cap < need) {
        if (new_cap > (size_t)UINT_MAX / 2u) { new_cap = need; break; }
        new_cap *= 2u;
    }
    if (struct_stride > 0u) {
        size_t rem = new_cap % (size_t)struct_stride;
        if (rem != 0u) {
            size_t add = (size_t)struct_stride - rem;
            if (new_cap <= (size_t)UINT_MAX - add) new_cap += add;
            else new_cap = need;
        }
    }
    D3D11_BUFFER_DESC bd;
    memset(&bd, 0, sizeof(bd));
    bd.ByteWidth = (UINT)new_cap;
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = bind_flags;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    bd.MiscFlags = misc_flags;
    bd.StructureByteStride = struct_stride;
    ID3D11Buffer *nb = NULL;
    if (!win_check_hr(c, ID3D11Device_CreateBuffer(c->dev, &bd, NULL, &nb))) return 0;
    if (*buf != NULL) ID3D11Buffer_Release(*buf);
    *buf = nb;
    *cap = new_cap;
    if (recreated != NULL) *recreated = 1;
    return 1;
}

static int win_upload_dyn_buf(FletchWinCtx *c, ID3D11Buffer *buf, const void *src, size_t bytes) {
    D3D11_MAPPED_SUBRESOURCE mr;
    if (!win_check_hr(c, ID3D11DeviceContext_Map(c->ic, (ID3D11Resource *)buf, 0u, D3D11_MAP_WRITE_DISCARD, 0u, &mr)) || mr.pData == NULL) {
        return 0;
    }
    memcpy(mr.pData, src, bytes);
    ID3D11DeviceContext_Unmap(c->ic, (ID3D11Resource *)buf, 0u);
    return 1;
}

static int win_submit_common(
    FletchWinCtx *c,
    int is_3d,
    const void *verts,
    size_t vert_bytes,
    UINT stride,
    const uint32_t *indices,
    size_t index_count,
    const FletchWinDrawCmd *cmds,
    size_t cmd_count,
    const FletchWinInstance3D *instances,
    size_t instance_count,
    const FletchWinUniforms3D *uniforms,
    ID3D11Buffer *static_vb,
    ID3D11Buffer *static_ib
) {
    int depth_only = (is_3d && c->shadow_active && c->shadow_dsv != NULL && c->shadow_size > 0u) ? 1 : 0;
    ID3D11RenderTargetView *rtv = NULL;
    ID3D11DepthStencilView *dsv = NULL;
    uint32_t aw = 0u, ah = 0u;
    if (depth_only) {
        dsv = c->shadow_dsv;
        aw = c->shadow_w ? c->shadow_w : c->shadow_size;
        ah = c->shadow_h ? c->shadow_h : c->shadow_size;
    } else {
        win_active_target(c, &rtv, &dsv, &aw, &ah);
        if (rtv == NULL || aw == 0u || ah == 0u) return 0;
    }

    D3D11_RECT sc;
    sc.left = 0; sc.top = 0; sc.right = (LONG)aw; sc.bottom = (LONG)ah;
    if (!depth_only && c->scissor_enabled) {
        int64_t x0 = c->scissor_x < 0 ? 0 : (int64_t)c->scissor_x;
        int64_t y0 = c->scissor_y < 0 ? 0 : (int64_t)c->scissor_y;
        int64_t x1 = (int64_t)c->scissor_x + (int64_t)c->scissor_w;
        int64_t y1 = (int64_t)c->scissor_y + (int64_t)c->scissor_h;
        if (x1 > (int64_t)aw) x1 = (int64_t)aw;
        if (y1 > (int64_t)ah) y1 = (int64_t)ah;
        if (x1 <= x0 || y1 <= y0) return 1;
        sc.left = (LONG)x0; sc.top = (LONG)y0; sc.right = (LONG)x1; sc.bottom = (LONG)y1;
    }

    int use_static = (static_vb != NULL && static_ib != NULL);
    ID3D11Buffer *vb = static_vb;
    ID3D11Buffer *ib = static_ib;
    if (!use_static) {
        if (index_count > SIZE_MAX / sizeof(uint32_t) || vert_bytes > (size_t)UINT_MAX) return 0;
        size_t idx_bytes = index_count * sizeof(uint32_t);
        if (!win_ensure_dyn_buf(c, &c->dyn_vb, &c->dyn_vb_cap, vert_bytes, D3D11_BIND_VERTEX_BUFFER, 0u, 0u, NULL)) return 0;
        if (!win_upload_dyn_buf(c, c->dyn_vb, verts, vert_bytes)) return 0;
        if (!win_ensure_dyn_buf(c, &c->dyn_ib, &c->dyn_ib_cap, idx_bytes, D3D11_BIND_INDEX_BUFFER, 0u, 0u, NULL)) return 0;
        if (!win_upload_dyn_buf(c, c->dyn_ib, indices, idx_bytes)) return 0;
        vb = c->dyn_vb;
        ib = c->dyn_ib;
    }

    int instanced = (is_3d && instances != NULL && instance_count > 0u) ? 1 : 0;
    if (instanced) {
        if (instance_count > SIZE_MAX / sizeof(FletchWinInstance3D)) return 0;
        size_t inst_bytes = instance_count * sizeof(FletchWinInstance3D);
        int recreated = 0;
        if (!win_ensure_dyn_buf(c, &c->dyn_inst, &c->dyn_inst_cap, inst_bytes, D3D11_BIND_SHADER_RESOURCE,
                D3D11_RESOURCE_MISC_BUFFER_STRUCTURED, (UINT)sizeof(FletchWinInstance3D), &recreated)) {
            return 0;
        }
        if (recreated || c->dyn_inst_srv == NULL) {
            if (c->dyn_inst_srv != NULL) { ID3D11ShaderResourceView_Release(c->dyn_inst_srv); c->dyn_inst_srv = NULL; }
            D3D11_SHADER_RESOURCE_VIEW_DESC srvd;
            memset(&srvd, 0, sizeof(srvd));
            srvd.Format = DXGI_FORMAT_UNKNOWN;
            srvd.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
            srvd.Buffer.FirstElement = 0u;
            srvd.Buffer.NumElements = (UINT)(c->dyn_inst_cap / sizeof(FletchWinInstance3D));
            if (FAILED(ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)c->dyn_inst, &srvd, &c->dyn_inst_srv))) {
                return 0;
            }
        }
        if (!win_upload_dyn_buf(c, c->dyn_inst, instances, inst_bytes)) return 0;
    }
    ID3D11ShaderResourceView *inst_srv = instanced ? c->dyn_inst_srv : NULL;

    ID3D11ShaderResourceView *null_srvs[2] = { NULL, NULL };
    ID3D11ShaderResourceView *null_srv = NULL;
    win_unbind_ps_srvs(c);
    if (depth_only) {
        ID3D11DeviceContext_OMSetRenderTargets(c->ic, 0u, NULL, dsv);
    } else {
        ID3D11DeviceContext_OMSetRenderTargets(c->ic, 1u, &rtv, dsv);
    }

    D3D11_VIEWPORT vp;
    vp.TopLeftX = (depth_only && c->shadow_csm && c->shadow_cascade) ? (float)c->shadow_size : 0.0f;
    vp.TopLeftY = 0.0f;
    vp.Width = (depth_only && c->shadow_csm) ? (float)c->shadow_size : (float)aw;
    vp.Height = (float)ah;
    vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;
    ID3D11DeviceContext_RSSetViewports(c->ic, 1u, &vp);
    ID3D11DeviceContext_RSSetScissorRects(c->ic, 1u, &sc);
    ID3D11DeviceContext_RSSetState(c->ic, (is_3d && !depth_only) ? c->rs3d[c->cull_mode_3d <= 2u ? c->cull_mode_3d : 0u] : c->rs);

    float bf[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    uint32_t bm = (!depth_only && c->blend_mode < 4u) ? c->blend_mode : 0u;
    ID3D11DeviceContext_OMSetBlendState(c->ic, c->blend[bm], bf, 0xFFFFFFFFu);
    ID3D11DeviceContext_OMSetDepthStencilState(c->ic, is_3d ? (depth_only ? c->ds3d : c->ds3d_states[c->depth_test_3d <= 2u ? c->depth_test_3d : 0u][c->depth_write_3d ? 1u : 0u]) : c->ds2d, 0u);
    ID3D11DeviceContext_IASetPrimitiveTopology(c->ic, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_IASetInputLayout(c->ic, is_3d ? c->il3d : c->il2d);
    UINT offset = 0u;
    ID3D11DeviceContext_IASetVertexBuffers(c->ic, 0u, 1u, &vb, &stride, &offset);
    ID3D11DeviceContext_IASetIndexBuffer(c->ic, ib, DXGI_FORMAT_R32_UINT, 0u);

    if (depth_only) {
        const FletchWinEnvShadowUniforms *senv = (c->shadow_csm && c->shadow_cascade) ? &c->shadow_vp1 : &c->env3d;
        int use_c3d_sh = (c->c3d_active && (size_t)c->c3d_slot < c->sh3d_len &&
            c->shaders_3d[c->c3d_slot].alive && c->shaders_3d[c->c3d_slot].gen == c->c3d_gen &&
            c->shaders_3d[c->c3d_slot].vs_shadow != NULL);
        if (use_c3d_sh) {
            FletchWinShader3DSlot *cs = &c->shaders_3d[c->c3d_slot];
            FletchWinShader3DScene sc_sh = c->c3d_scene;
            memcpy(sc_sh.vp, senv->light_vp, sizeof(sc_sh.vp));
            ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)c->cb_c3d_scene, 0u, NULL, &sc_sh, 0u, 0u);
            ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)c->cb_c3d_params, 0u, NULL, c->c3d_params, 0u, 0u);
            ID3D11Buffer *scbs[2] = { c->cb_c3d_scene, c->cb_c3d_params };
            ID3D11DeviceContext_VSSetShader(c->ic, (instanced && cs->vs_shadow_inst != NULL) ? cs->vs_shadow_inst : cs->vs_shadow, NULL, 0u);
            ID3D11DeviceContext_PSSetShader(c->ic, NULL, NULL, 0u);
            ID3D11DeviceContext_VSSetConstantBuffers(c->ic, 0u, 2u, scbs);
            ID3D11ShaderResourceView *aux_srvs[8];
            ID3D11SamplerState *aux_smps[8];
            for (uint32_t ai = 0u; ai < 8u; ai++) {
                aux_srvs[ai] = c->white_srv;
                aux_smps[ai] = c->samplers[0];
                if (c->c3d_aux_gen[ai] != 0u && c->c3d_aux_slot[ai] < c->tex_len &&
                    !win_is_active_rt_tex(c, c->c3d_aux_slot[ai], c->c3d_aux_gen[ai]) &&
                    c->tex[c->c3d_aux_slot[ai]].alive && c->tex[c->c3d_aux_slot[ai]].gen == c->c3d_aux_gen[ai] &&
                    c->tex[c->c3d_aux_slot[ai]].srv != NULL && c->tex[c->c3d_aux_slot[ai]].tex != c->shadow_tex) {
                    aux_srvs[ai] = c->tex[c->c3d_aux_slot[ai]].srv;
                    aux_smps[ai] = win_tex_sampler(c, &c->tex[c->c3d_aux_slot[ai]]);
                }
            }
            ID3D11DeviceContext_VSSetShaderResources(c->ic, 3u, 8u, aux_srvs);
            ID3D11DeviceContext_VSSetSamplers(c->ic, 2u, 8u, aux_smps);
        } else {
            ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)c->cb_env, 0u, NULL, senv, 0u, 0u);
            c->env_dirty = 1;
            ID3D11DeviceContext_VSSetShader(c->ic, instanced ? c->vs_shadow_inst : c->vs_shadow, NULL, 0u);
            ID3D11DeviceContext_PSSetShader(c->ic, NULL, NULL, 0u);
            ID3D11DeviceContext_VSSetConstantBuffers(c->ic, 1u, 1u, &c->cb_env);
        }
        if (instanced) {
            ID3D11DeviceContext_VSSetShaderResources(c->ic, 2u, 1u, &inst_srv);
        }
        for (size_t i = 0u; i < cmd_count; i++) {
            if (instanced) {
                ID3D11DeviceContext_DrawIndexedInstanced(c->ic, cmds[i].index_count, (UINT)instance_count, cmds[i].first_index, 0, 0u);
            } else {
                ID3D11DeviceContext_DrawIndexed(c->ic, cmds[i].index_count, cmds[i].first_index, 0);
            }
        }
        if (use_c3d_sh) {
            win_unbind_vs_srvs(c);
        } else if (instanced) {
            ID3D11DeviceContext_VSSetShaderResources(c->ic, 2u, 1u, &null_srv);
        }
        ID3D11DeviceContext_OMSetRenderTargets(c->ic, 0u, NULL, NULL);
    } else if (is_3d) {
        int use_c3d = (c->c3d_active && (size_t)c->c3d_slot < c->sh3d_len &&
            c->shaders_3d[c->c3d_slot].alive && c->shaders_3d[c->c3d_slot].gen == c->c3d_gen);
        int pbr_flags = (uniforms != NULL) ? (int)(uniforms->camera_pos[3] + 0.5f) : 0;
        if (use_c3d) {
            FletchWinShader3DSlot *cs = &c->shaders_3d[c->c3d_slot];
            FletchWinShader3DScene sc_copy = c->c3d_scene;
            sc_copy.env_params[0] = win_active_is_hdr(c) ? 65504.0f : 1.0f;
            ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)c->cb_c3d_scene, 0u, NULL, &sc_copy, 0u, 0u);
            ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)c->cb_c3d_params, 0u, NULL, c->c3d_params, 0u, 0u);
            if (c->env_dirty) {
                ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)c->cb_env, 0u, NULL, &c->env3d, 0u, 0u);
                c->env_dirty = 0;
            }
            FletchWinExt3DUniforms ext_copy = c->ext3d;
            ext_copy.extra_meta[2] = (float)aw;
            ext_copy.extra_meta[3] = (float)ah;
            ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)c->cb_ext3d, 0u, NULL, &ext_copy, 0u, 0u);
            c->ext_dirty = 0;
            ID3D11Buffer *cbs[4] = { c->cb_c3d_scene, c->cb_c3d_params, c->cb_env, c->cb_ext3d };
            ID3D11DeviceContext_VSSetShader(c->ic, instanced ? cs->vs_inst : cs->vs, NULL, 0u);
            ID3D11DeviceContext_PSSetShader(c->ic, cs->ps, NULL, 0u);
            ID3D11DeviceContext_VSSetConstantBuffers(c->ic, 0u, 4u, cbs);
            ID3D11DeviceContext_PSSetConstantBuffers(c->ic, 0u, 4u, cbs);
            ID3D11ShaderResourceView *aux_srvs[8];
            ID3D11SamplerState *aux_smps[8];
            for (uint32_t ai = 0u; ai < 8u; ai++) {
                aux_srvs[ai] = c->white_srv;
                aux_smps[ai] = c->samplers[0];
                if (c->c3d_aux_gen[ai] != 0u && c->c3d_aux_slot[ai] < c->tex_len &&
                    !win_is_active_rt_tex(c, c->c3d_aux_slot[ai], c->c3d_aux_gen[ai]) &&
                    c->tex[c->c3d_aux_slot[ai]].alive && c->tex[c->c3d_aux_slot[ai]].gen == c->c3d_aux_gen[ai] &&
                    c->tex[c->c3d_aux_slot[ai]].srv != NULL) {
                    FletchWinTexSlot *ats = &c->tex[c->c3d_aux_slot[ai]];
                    aux_srvs[ai] = ats->srv;
                    aux_smps[ai] = win_tex_sampler(c, ats);
                }
            }
            ID3D11DeviceContext_VSSetShaderResources(c->ic, 3u, 8u, aux_srvs);
            ID3D11DeviceContext_VSSetSamplers(c->ic, 2u, 8u, aux_smps);
            ID3D11DeviceContext_PSSetShaderResources(c->ic, 3u, 8u, aux_srvs);
            ID3D11DeviceContext_PSSetSamplers(c->ic, 2u, 8u, aux_smps);
            ID3D11ShaderResourceView *sd_srv = c->dummy_shadow_srv;
            if (c->c3d_depth_gen != 0u && c->c3d_depth_slot < c->tex_len &&
                !win_is_active_rt_tex(c, c->c3d_depth_slot, c->c3d_depth_gen)) {
                FletchWinTexSlot *dts = &c->tex[c->c3d_depth_slot];
                if (dts->alive && dts->gen == c->c3d_depth_gen && dts->is_depth && dts->srv != NULL) {
                    sd_srv = dts->srv;
                }
            }
            ID3D11DeviceContext_PSSetShaderResources(c->ic, 11u, 1u, &sd_srv);
        } else {
            FletchWinUniforms3D u_copy = *uniforms;
            u_copy.l3_cone[3] = win_active_is_hdr(c) ? 1.0f : 0.0f;
            ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)c->cb3d, 0u, NULL, &u_copy, 0u, 0u);
            if (c->env_dirty) {
                ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)c->cb_env, 0u, NULL, &c->env3d, 0u, 0u);
                c->env_dirty = 0;
            }
            FletchWinExt3DUniforms ext_copy = c->ext3d;
            ext_copy.extra_meta[2] = (float)aw;
            ext_copy.extra_meta[3] = (float)ah;
            ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)c->cb_ext3d, 0u, NULL, &ext_copy, 0u, 0u);
            c->ext_dirty = 0;
            ID3D11Buffer *cbs[3] = { c->cb3d, c->cb_env, c->cb_ext3d };
            ID3D11DeviceContext_VSSetShader(c->ic, instanced ? c->vs3d_inst : c->vs3d, NULL, 0u);
            ID3D11DeviceContext_PSSetShader(c->ic, c->ps3d, NULL, 0u);
            ID3D11DeviceContext_VSSetConstantBuffers(c->ic, 0u, 3u, cbs);
            ID3D11DeviceContext_PSSetConstantBuffers(c->ic, 0u, 3u, cbs);
        }
        if (instanced) {
            ID3D11DeviceContext_VSSetShaderResources(c->ic, 2u, 1u, &inst_srv);
        }
        ID3D11ShaderResourceView *sh_srv = (!c->shadow_active && c->env3d.shadow_params[0] > 0.5f && c->shadow_srv != NULL) ? c->shadow_srv : c->dummy_shadow_srv;
        ID3D11DeviceContext_PSSetShaderResources(c->ic, 1u, 1u, &sh_srv);
        if (!use_c3d && pbr_flags != 0) {
            ID3D11ShaderResourceView *pbr_srvs[3] = { c->white_srv, c->white_srv, c->white_srv };
            ID3D11SamplerState *pbr_smps[3] = { c->samplers[0], c->samplers[0], c->samplers[0] };
            if ((pbr_flags & 1) != 0 && c->pbr_normal_gen != 0u && c->pbr_normal_slot < c->tex_len &&
                !win_is_active_rt_tex(c, c->pbr_normal_slot, c->pbr_normal_gen) &&
                c->tex[c->pbr_normal_slot].alive && c->tex[c->pbr_normal_slot].gen == c->pbr_normal_gen && c->tex[c->pbr_normal_slot].srv != NULL) {
                FletchWinTexSlot *pts = &c->tex[c->pbr_normal_slot];
                pbr_srvs[0] = pts->srv;
                pbr_smps[0] = win_tex_sampler(c, pts);
            }
            if ((pbr_flags & 2) != 0 && c->pbr_mr_gen != 0u && c->pbr_mr_slot < c->tex_len &&
                !win_is_active_rt_tex(c, c->pbr_mr_slot, c->pbr_mr_gen) &&
                c->tex[c->pbr_mr_slot].alive && c->tex[c->pbr_mr_slot].gen == c->pbr_mr_gen && c->tex[c->pbr_mr_slot].srv != NULL) {
                FletchWinTexSlot *pts = &c->tex[c->pbr_mr_slot];
                pbr_srvs[1] = pts->srv;
                pbr_smps[1] = win_tex_sampler(c, pts);
            }
            if ((pbr_flags & 4) != 0 && c->pbr_em_gen != 0u && c->pbr_em_slot < c->tex_len &&
                !win_is_active_rt_tex(c, c->pbr_em_slot, c->pbr_em_gen) &&
                c->tex[c->pbr_em_slot].alive && c->tex[c->pbr_em_slot].gen == c->pbr_em_gen && c->tex[c->pbr_em_slot].srv != NULL) {
                FletchWinTexSlot *pts = &c->tex[c->pbr_em_slot];
                pbr_srvs[2] = pts->srv;
                pbr_smps[2] = win_tex_sampler(c, pts);
            }
            ID3D11DeviceContext_PSSetShaderResources(c->ic, 3u, 3u, pbr_srvs);
            ID3D11DeviceContext_PSSetSamplers(c->ic, 2u, 3u, pbr_smps);
        }
        ID3D11DeviceContext_PSSetSamplers(c->ic, 1u, 1u, &c->shadow_sampler);
        for (size_t i = 0u; i < cmd_count; i++) {
            ID3D11ShaderResourceView *srv = c->white_srv;
            uint32_t sidx = 0u;
            uint32_t tslot = cmds[i].tex_slot;
            uint32_t tgen = cmds[i].tex_gen;
            if (tgen != 0u && tslot < c->tex_len &&
                !win_is_active_rt_tex(c, tslot, tgen)) {
                FletchWinTexSlot *ts = &c->tex[tslot];
                if (ts->alive && ts->gen == tgen && ts->srv != NULL) {
                    srv = ts->srv;
                    uint32_t fi = ts->filter <= 2u ? (uint32_t)ts->filter : 1u;
                    uint32_t ai = ts->aniso <= 4u ? (uint32_t)ts->aniso : 0u;
                    sidx = fi * 10u + (uint32_t)(ts->wrap & 1u) * 5u + ai;
                }
            }
            ID3D11DeviceContext_PSSetShaderResources(c->ic, 0u, 1u, &srv);
            ID3D11DeviceContext_PSSetSamplers(c->ic, 0u, 1u, &c->samplers[sidx]);
            if (instanced) {
                ID3D11DeviceContext_DrawIndexedInstanced(c->ic, cmds[i].index_count, (UINT)instance_count, cmds[i].first_index, 0, 0u);
            } else {
                ID3D11DeviceContext_DrawIndexed(c->ic, cmds[i].index_count, cmds[i].first_index, 0);
            }
        }
        if (use_c3d) {
            win_unbind_vs_srvs(c);
            win_unbind_ps_srvs(c);
        } else {
            if (instanced) {
                ID3D11DeviceContext_VSSetShaderResources(c->ic, 2u, 1u, &null_srv);
            }
            if (pbr_flags != 0) {
                ID3D11ShaderResourceView *null_pbr[3] = { NULL, NULL, NULL };
                ID3D11DeviceContext_PSSetShaderResources(c->ic, 3u, 3u, null_pbr);
            }
            ID3D11DeviceContext_PSSetShaderResources(c->ic, 0u, 2u, null_srvs);
        }
    } else {
        FletchWinUniforms2D u2;
        u2.viewport_w = (float)aw; u2.viewport_h = (float)ah; u2.pad0 = 0.0f; u2.pad1 = 0.0f;
        ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)c->cb2d, 0u, NULL, &u2, 0u, 0u);
        ID3D11DeviceContext_VSSetShader(c->ic, c->vs2d, NULL, 0u);
        ID3D11DeviceContext_PSSetShader(c->ic, c->ps, NULL, 0u);
        ID3D11DeviceContext_VSSetConstantBuffers(c->ic, 0u, 1u, &c->cb2d);
        for (size_t i = 0u; i < cmd_count; i++) {
            ID3D11ShaderResourceView *srv = c->white_srv;
            uint32_t sidx = 0u;
            uint32_t tslot = cmds[i].tex_slot;
            uint32_t tgen = cmds[i].tex_gen;
            if (tgen != 0u && tslot < c->tex_len &&
                !win_is_active_rt_tex(c, tslot, tgen)) {
                FletchWinTexSlot *ts = &c->tex[tslot];
                if (ts->alive && ts->gen == tgen && ts->srv != NULL) {
                    srv = ts->srv;
                    uint32_t fi = ts->filter <= 2u ? (uint32_t)ts->filter : 1u;
                    uint32_t ai = ts->aniso <= 4u ? (uint32_t)ts->aniso : 0u;
                    sidx = fi * 10u + (uint32_t)(ts->wrap & 1u) * 5u + ai;
                }
            }
            ID3D11DeviceContext_PSSetShaderResources(c->ic, 0u, 1u, &srv);
            ID3D11DeviceContext_PSSetSamplers(c->ic, 0u, 1u, &c->samplers[sidx]);
            ID3D11DeviceContext_DrawIndexed(c->ic, cmds[i].index_count, cmds[i].first_index, 0);
        }
        ID3D11DeviceContext_PSSetShaderResources(c->ic, 0u, 1u, &null_srv);
    }

    return 1;
}

int32_t fletch_win_begin_frame(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (handle == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->d3d_ready && c->swap != NULL && c->rtv == NULL && c->width > 0u && c->height > 0u) {
        HRESULT hr = IDXGISwapChain_ResizeBuffers(c->swap, 0u, c->width, c->height, DXGI_FORMAT_UNKNOWN, 0u);
        if (FAILED(hr)) {
            if (win_hr_device_lost(hr)) {
                c->d3d_ready = 0;
            }
            return 0;
        }
        if (!win_create_main_targets(c, c->width, c->height)) {
            return 0;
        }
    }
    c->clear_rgba[0] = r; c->clear_rgba[1] = g; c->clear_rgba[2] = b; c->clear_rgba[3] = a;
    return fletch_win_clear_active(handle, r, g, b, a);
}

int32_t fletch_win_submit_batch(
    uint64_t handle,
    const FletchWinVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchWinDrawCmd *cmds,
    size_t cmd_count
) {
    if (handle == 0u) return 0;
    if (vert_count == 0u || index_count == 0u || cmd_count == 0u) return 1;
    if (verts == NULL || indices == NULL || cmds == NULL || !validate_cmds(index_count, cmds, cmd_count)) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0;
    if (vert_count > SIZE_MAX / sizeof(FletchWinVertex2D)) return 0;
    return win_submit_common(c, 0, verts, vert_count * sizeof(FletchWinVertex2D), (UINT)sizeof(FletchWinVertex2D), indices, index_count, cmds, cmd_count, NULL, 0u, NULL, NULL, NULL);
}

int32_t fletch_win_submit_batch_3d(
    uint64_t handle,
    const FletchWinVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchWinDrawCmd *cmds,
    size_t cmd_count,
    const FletchWinUniforms3D *uniforms
) {
    if (handle == 0u) return 0;
    if (vert_count == 0u || index_count == 0u || cmd_count == 0u) return 1;
    if (verts == NULL || indices == NULL || cmds == NULL || uniforms == NULL || !validate_cmds(index_count, cmds, cmd_count)) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0;
    if (vert_count > SIZE_MAX / sizeof(FletchWinVertex3D)) return 0;
    return win_submit_common(c, 1, verts, vert_count * sizeof(FletchWinVertex3D), (UINT)sizeof(FletchWinVertex3D), indices, index_count, cmds, cmd_count, NULL, 0u, uniforms, NULL, NULL);
}

int32_t fletch_win_shadow_begin(
    uint64_t handle,
    uint32_t map_size,
    const FletchWinEnvShadowUniforms *env
) {
    if (handle == 0u || env == NULL || map_size == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0;
    uint32_t sz = map_size < 32u ? 32u : (map_size > 2048u ? 2048u : map_size);
    ID3D11ShaderResourceView *null_srvs[2] = { NULL, NULL };
    ID3D11DeviceContext_PSSetShaderResources(c->ic, 0u, 2u, null_srvs);
    if (c->shadow_tex == NULL || c->shadow_w != sz || c->shadow_h != sz) {
        if (c->shadow_srv != NULL) { ID3D11ShaderResourceView_Release(c->shadow_srv); c->shadow_srv = NULL; }
        if (c->shadow_dsv != NULL) { ID3D11DepthStencilView_Release(c->shadow_dsv); c->shadow_dsv = NULL; }
        if (c->shadow_tex != NULL) { ID3D11Texture2D_Release(c->shadow_tex); c->shadow_tex = NULL; }
        c->shadow_size = 0u;
        D3D11_TEXTURE2D_DESC td;
        memset(&td, 0, sizeof(td));
        td.Width = sz; td.Height = sz; td.MipLevels = 1u; td.ArraySize = 1u;
        td.Format = DXGI_FORMAT_R32_TYPELESS; td.SampleDesc.Count = 1u;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
        if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &td, NULL, &c->shadow_tex))) {
            c->shadow_active = 0; c->env3d.shadow_params[0] = 0.0f; c->env_dirty = 1;
            return 0;
        }
        D3D11_DEPTH_STENCIL_VIEW_DESC dsvd;
        memset(&dsvd, 0, sizeof(dsvd));
        dsvd.Format = DXGI_FORMAT_D32_FLOAT;
        dsvd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
        if (!win_check_hr(c, ID3D11Device_CreateDepthStencilView(c->dev, (ID3D11Resource *)c->shadow_tex, &dsvd, &c->shadow_dsv))) {
            ID3D11Texture2D_Release(c->shadow_tex); c->shadow_tex = NULL;
            c->shadow_active = 0; c->env3d.shadow_params[0] = 0.0f; c->env_dirty = 1;
            return 0;
        }
        D3D11_SHADER_RESOURCE_VIEW_DESC srvd;
        memset(&srvd, 0, sizeof(srvd));
        srvd.Format = DXGI_FORMAT_R32_FLOAT;
        srvd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        srvd.Texture2D.MostDetailedMip = 0u;
        srvd.Texture2D.MipLevels = 1u;
        if (!win_check_hr(c, ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)c->shadow_tex, &srvd, &c->shadow_srv))) {
            ID3D11DepthStencilView_Release(c->shadow_dsv); c->shadow_dsv = NULL;
            ID3D11Texture2D_Release(c->shadow_tex); c->shadow_tex = NULL;
            c->shadow_active = 0; c->env3d.shadow_params[0] = 0.0f; c->env_dirty = 1;
            return 0;
        }
        c->shadow_size = sz; c->shadow_w = sz; c->shadow_h = sz;
    }
    c->shadow_csm = 0; c->shadow_cascade = 0u;
    c->env3d = *env;
    c->env_dirty = 1;
    c->shadow_active = 1;
    ID3D11DeviceContext_ClearDepthStencilView(c->ic, c->shadow_dsv, D3D11_CLEAR_DEPTH, 1.0f, 0u);
    return 1;
}

int32_t fletch_win_shadow_end(uint64_t handle) {
    if (handle == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0;
    ID3D11DeviceContext_OMSetRenderTargets(c->ic, 0u, NULL, NULL);
    c->shadow_active = 0;
    return 1;
}

void fletch_win_shadow_clear(uint64_t handle) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    c->shadow_active = 0;
    c->shadow_csm = 0;
    c->shadow_cascade = 0u;
    c->env3d.shadow_params[0] = 0.0f;
    c->ext3d.csm_params[0] = 0.0f;
    c->env_dirty = 1;
    c->ext_dirty = 1;
    if (c->d3d_ready && c->shadow_dsv != NULL) {
        ID3D11ShaderResourceView *null_srvs[2] = { NULL, NULL };
        ID3D11DeviceContext_PSSetShaderResources(c->ic, 0u, 2u, null_srvs);
        ID3D11DeviceContext_ClearDepthStencilView(c->ic, c->shadow_dsv, D3D11_CLEAR_DEPTH, 1.0f, 0u);
    }
}

void fletch_win_set_env_3d(uint64_t handle, const FletchWinEnvShadowUniforms *env) {
    if (handle == 0u || env == NULL) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    c->env3d = *env;
    c->env_dirty = 1;
}

void fletch_win_set_ext_3d(uint64_t handle, const FletchWinExt3DUniforms *ext) {
    if (handle == 0u || ext == NULL) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    c->ext3d = *ext;
    c->ext_dirty = 1;
}

int32_t fletch_win_begin_shadow_cascade_3d(
    uint64_t handle,
    uint32_t cascade,
    uint32_t map_size,
    const FletchWinEnvShadowUniforms *env
) {
    if (handle == 0u || env == NULL || map_size == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0;
    uint32_t sz = map_size < 32u ? 32u : (map_size > 2048u ? 2048u : map_size);
    uint32_t aw = sz * 2u;
    ID3D11ShaderResourceView *null_srvs[2] = { NULL, NULL };
    ID3D11DeviceContext_PSSetShaderResources(c->ic, 0u, 2u, null_srvs);
    int need_clear = (cascade == 0u) ? 1 : 0;
    if (c->shadow_tex == NULL || c->shadow_w != aw || c->shadow_h != sz) {
        if (c->shadow_srv != NULL) { ID3D11ShaderResourceView_Release(c->shadow_srv); c->shadow_srv = NULL; }
        if (c->shadow_dsv != NULL) { ID3D11DepthStencilView_Release(c->shadow_dsv); c->shadow_dsv = NULL; }
        if (c->shadow_tex != NULL) { ID3D11Texture2D_Release(c->shadow_tex); c->shadow_tex = NULL; }
        c->shadow_size = 0u; c->shadow_w = 0u; c->shadow_h = 0u;
        D3D11_TEXTURE2D_DESC td;
        memset(&td, 0, sizeof(td));
        td.Width = aw; td.Height = sz; td.MipLevels = 1u; td.ArraySize = 1u;
        td.Format = DXGI_FORMAT_R32_TYPELESS; td.SampleDesc.Count = 1u;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
        if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &td, NULL, &c->shadow_tex))) {
            c->shadow_active = 0; c->shadow_csm = 0; c->env3d.shadow_params[0] = 0.0f; c->env_dirty = 1;
            return 0;
        }
        D3D11_DEPTH_STENCIL_VIEW_DESC dsvd;
        memset(&dsvd, 0, sizeof(dsvd));
        dsvd.Format = DXGI_FORMAT_D32_FLOAT;
        dsvd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
        if (!win_check_hr(c, ID3D11Device_CreateDepthStencilView(c->dev, (ID3D11Resource *)c->shadow_tex, &dsvd, &c->shadow_dsv))) {
            ID3D11Texture2D_Release(c->shadow_tex); c->shadow_tex = NULL;
            c->shadow_active = 0; c->shadow_csm = 0; c->env3d.shadow_params[0] = 0.0f; c->env_dirty = 1;
            return 0;
        }
        D3D11_SHADER_RESOURCE_VIEW_DESC srvd;
        memset(&srvd, 0, sizeof(srvd));
        srvd.Format = DXGI_FORMAT_R32_FLOAT;
        srvd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        srvd.Texture2D.MostDetailedMip = 0u;
        srvd.Texture2D.MipLevels = 1u;
        if (!win_check_hr(c, ID3D11Device_CreateShaderResourceView(c->dev, (ID3D11Resource *)c->shadow_tex, &srvd, &c->shadow_srv))) {
            ID3D11DepthStencilView_Release(c->shadow_dsv); c->shadow_dsv = NULL;
            ID3D11Texture2D_Release(c->shadow_tex); c->shadow_tex = NULL;
            c->shadow_active = 0; c->shadow_csm = 0; c->env3d.shadow_params[0] = 0.0f; c->env_dirty = 1;
            return 0;
        }
        c->shadow_size = sz; c->shadow_w = aw; c->shadow_h = sz;
        need_clear = 1;
    }
    if (cascade == 0u) {
        c->env3d = *env;
        c->env_dirty = 1;
        c->shadow_cascade = 0u;
    } else {
        c->shadow_vp1 = *env;
        c->shadow_cascade = 1u;
    }
    c->shadow_csm = 1;
    c->shadow_active = 1;
    if (need_clear) {
        ID3D11DeviceContext_ClearDepthStencilView(c->ic, c->shadow_dsv, D3D11_CLEAR_DEPTH, 1.0f, 0u);
    }
    return 1;
}

uint64_t fletch_win_shader3d_create(uint64_t handle, const uint8_t *hlsl_src, size_t hlsl_len) {
    if (handle == 0u || hlsl_src == NULL || hlsl_len == 0u) return 0u;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0u;
    ID3DBlob *vb = NULL, *vbi = NULL, *vsb = NULL, *vsbi = NULL, *pb = NULL, *err = NULL;
    HRESULT hr = D3DCompile((const void *)hlsl_src, hlsl_len, "fletch3d.hlsl", NULL, NULL, "vs_main", "vs_5_0", 0u, 0u, &vb, &err);
    if (err != NULL) { ID3D10Blob_Release(err); err = NULL; }
    if (FAILED(hr) || vb == NULL) return 0u;
    hr = D3DCompile((const void *)hlsl_src, hlsl_len, "fletch3d.hlsl", NULL, NULL, "vs_inst_main", "vs_5_0", 0u, 0u, &vbi, &err);
    if (err != NULL) { ID3D10Blob_Release(err); err = NULL; }
    if (FAILED(hr) || vbi == NULL) { ID3D10Blob_Release(vb); return 0u; }
    hr = D3DCompile((const void *)hlsl_src, hlsl_len, "fletch3d.hlsl", NULL, NULL, "vs_shadow_main", "vs_5_0", 0u, 0u, &vsb, &err);
    if (err != NULL) { ID3D10Blob_Release(err); err = NULL; }
    if (FAILED(hr)) { vsb = NULL; }
    hr = D3DCompile((const void *)hlsl_src, hlsl_len, "fletch3d.hlsl", NULL, NULL, "vs_shadow_inst_main", "vs_5_0", 0u, 0u, &vsbi, &err);
    if (err != NULL) { ID3D10Blob_Release(err); err = NULL; }
    if (FAILED(hr)) { vsbi = NULL; }
    hr = D3DCompile((const void *)hlsl_src, hlsl_len, "fletch3d.hlsl", NULL, NULL, "ps_main", "ps_5_0", 0u, 0u, &pb, &err);
    if (err != NULL) { ID3D10Blob_Release(err); err = NULL; }
    if (FAILED(hr) || pb == NULL) {
        if (vsbi != NULL) ID3D10Blob_Release(vsbi);
        if (vsb != NULL) ID3D10Blob_Release(vsb);
        ID3D10Blob_Release(vb); ID3D10Blob_Release(vbi); return 0u;
    }
    ID3D11VertexShader *vs = NULL, *vs_inst = NULL, *vs_sh = NULL, *vs_sh_inst = NULL;
    ID3D11PixelShader *ps = NULL;
    HRESULT h1 = ID3D11Device_CreateVertexShader(c->dev, ID3D10Blob_GetBufferPointer(vb), ID3D10Blob_GetBufferSize(vb), NULL, &vs);
    HRESULT h2 = ID3D11Device_CreateVertexShader(c->dev, ID3D10Blob_GetBufferPointer(vbi), ID3D10Blob_GetBufferSize(vbi), NULL, &vs_inst);
    HRESULT h3 = ID3D11Device_CreatePixelShader(c->dev, ID3D10Blob_GetBufferPointer(pb), ID3D10Blob_GetBufferSize(pb), NULL, &ps);
    if (vsb != NULL) {
        if (FAILED(ID3D11Device_CreateVertexShader(c->dev, ID3D10Blob_GetBufferPointer(vsb), ID3D10Blob_GetBufferSize(vsb), NULL, &vs_sh))) vs_sh = NULL;
        ID3D10Blob_Release(vsb);
    }
    if (vsbi != NULL) {
        if (FAILED(ID3D11Device_CreateVertexShader(c->dev, ID3D10Blob_GetBufferPointer(vsbi), ID3D10Blob_GetBufferSize(vsbi), NULL, &vs_sh_inst))) vs_sh_inst = NULL;
        ID3D10Blob_Release(vsbi);
    }
    ID3D10Blob_Release(vb); ID3D10Blob_Release(vbi); ID3D10Blob_Release(pb);
    if (FAILED(h1) || FAILED(h2) || FAILED(h3) || vs == NULL || vs_inst == NULL || ps == NULL) {
        if (vs_sh_inst != NULL) ID3D11VertexShader_Release(vs_sh_inst);
        if (vs_sh != NULL) ID3D11VertexShader_Release(vs_sh);
        if (vs != NULL) ID3D11VertexShader_Release(vs);
        if (vs_inst != NULL) ID3D11VertexShader_Release(vs_inst);
        if (ps != NULL) ID3D11PixelShader_Release(ps);
        return 0u;
    }
    uint32_t slot = 0u, gen = 1u;
    if (c->sh3d_free_len > 0u) {
        slot = c->sh3d_free[--c->sh3d_free_len];
        gen = c->shaders_3d[slot].gen;
    } else {
        if (c->sh3d_len >= c->sh3d_cap) {
            size_t nc = c->sh3d_cap == 0u ? 16u : c->sh3d_cap * 2u;
            FletchWinShader3DSlot *ns = (FletchWinShader3DSlot *)realloc(c->shaders_3d, nc * sizeof(FletchWinShader3DSlot));
            if (ns == NULL) {
                if (vs_sh_inst != NULL) ID3D11VertexShader_Release(vs_sh_inst);
                if (vs_sh != NULL) ID3D11VertexShader_Release(vs_sh);
                ID3D11VertexShader_Release(vs);
                ID3D11VertexShader_Release(vs_inst);
                ID3D11PixelShader_Release(ps);
                return 0u;
            }
            memset(ns + c->sh3d_cap, 0, (nc - c->sh3d_cap) * sizeof(FletchWinShader3DSlot));
            c->shaders_3d = ns; c->sh3d_cap = nc;
        }
        slot = (uint32_t)c->sh3d_len++;
        gen = 1u;
    }
    c->shaders_3d[slot].vs = vs;
    c->shaders_3d[slot].vs_inst = vs_inst;
    c->shaders_3d[slot].vs_shadow = vs_sh;
    c->shaders_3d[slot].vs_shadow_inst = vs_sh_inst;
    c->shaders_3d[slot].ps = ps;
    c->shaders_3d[slot].gen = gen;
    c->shaders_3d[slot].alive = 1u;
    return ((uint64_t)gen << 32) | (uint64_t)slot;
}

int32_t fletch_win_shader3d_destroy(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || (size_t)slot >= c->sh3d_len) return 0;
    FletchWinShader3DSlot *ss = &c->shaders_3d[slot];
    if (!ss->alive || ss->gen != gen) return 0;
    if (ss->ps != NULL) { ID3D11PixelShader_Release(ss->ps); ss->ps = NULL; }
    if (ss->vs_shadow_inst != NULL) { ID3D11VertexShader_Release(ss->vs_shadow_inst); ss->vs_shadow_inst = NULL; }
    if (ss->vs_shadow != NULL) { ID3D11VertexShader_Release(ss->vs_shadow); ss->vs_shadow = NULL; }
    if (ss->vs_inst != NULL) { ID3D11VertexShader_Release(ss->vs_inst); ss->vs_inst = NULL; }
    if (ss->vs != NULL) { ID3D11VertexShader_Release(ss->vs); ss->vs = NULL; }
    ss->alive = 0u;
    ss->gen = (ss->gen == UINT32_MAX) ? 1u : (ss->gen + 1u);
    if (c->c3d_active && c->c3d_slot == slot && c->c3d_gen == gen) c->c3d_active = 0;
    if (c->sh3d_free_len >= c->sh3d_free_cap) {
        size_t nc = c->sh3d_free_cap == 0u ? 16u : c->sh3d_free_cap * 2u;
        uint32_t *nf = (uint32_t *)realloc(c->sh3d_free, nc * sizeof(uint32_t));
        if (nf == NULL) return 1;
        c->sh3d_free = nf; c->sh3d_free_cap = nc;
    }
    c->sh3d_free[c->sh3d_free_len++] = slot;
    return 1;
}

int32_t fletch_win_set_custom_shader_3d(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    uint32_t aux_tex_slot,
    uint32_t aux_tex_gen,
    const FletchWinShader3DScene *scene,
    const uint8_t *params_ptr,
    size_t params_len
) {
    if (handle == 0u || gen == 0u || scene == NULL) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || (size_t)slot >= c->sh3d_len) return 0;
    if (!c->shaders_3d[slot].alive || c->shaders_3d[slot].gen != gen) return 0;
    c->c3d_active = 1;
    c->c3d_slot = slot;
    c->c3d_gen = gen;
    c->c3d_aux_slot[0] = aux_tex_slot;
    c->c3d_aux_gen[0] = aux_tex_gen;
    c->c3d_scene = *scene;
    memset(c->c3d_params, 0, sizeof(c->c3d_params));
    if (params_ptr != NULL && params_len > 0u) {
        size_t cp = params_len < sizeof(c->c3d_params) ? params_len : sizeof(c->c3d_params);
        memcpy(c->c3d_params, params_ptr, cp);
    }
    return 1;
}

void fletch_win_set_custom_shader_3d_slot(uint64_t handle, uint32_t slot_idx, uint32_t tex_slot, uint32_t tex_gen) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (slot_idx < 8u) {
        c->c3d_aux_slot[slot_idx] = tex_slot;
        c->c3d_aux_gen[slot_idx] = tex_gen;
    } else if (slot_idx == 8u) {
        c->c3d_depth_slot = tex_slot;
        c->c3d_depth_gen = tex_gen;
    }
}

void fletch_win_clear_custom_shader_3d(uint64_t handle) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    c->c3d_active = 0;
}

void fletch_win_set_material_maps(
    uint64_t handle,
    uint32_t normal_slot,
    uint32_t normal_gen,
    uint32_t mr_slot,
    uint32_t mr_gen,
    uint32_t em_slot,
    uint32_t em_gen
) {
    if (handle == 0u) return;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    c->pbr_normal_slot = normal_slot;
    c->pbr_normal_gen = normal_gen;
    c->pbr_mr_slot = mr_slot;
    c->pbr_mr_gen = mr_gen;
    c->pbr_em_slot = em_slot;
    c->pbr_em_gen = em_gen;
}

int32_t fletch_win_draw_skybox_3d(
    uint64_t handle,
    const FletchWinSkyboxUniforms *sky_u,
    const FletchWinEnvShadowUniforms *env
) {
    if (handle == 0u || sky_u == NULL || env == NULL) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || c->vs_sky == NULL || c->ps_sky == NULL) return 0;
    ID3D11RenderTargetView *rtv = NULL;
    ID3D11DepthStencilView *dsv = NULL;
    uint32_t aw = 0u, ah = 0u;
    win_active_target(c, &rtv, &dsv, &aw, &ah);
    if (rtv == NULL || aw == 0u || ah == 0u) return 0;

    D3D11_RECT sc;
    sc.left = 0; sc.top = 0; sc.right = (LONG)aw; sc.bottom = (LONG)ah;
    if (c->scissor_enabled) {
        int64_t x0 = c->scissor_x < 0 ? 0 : (int64_t)c->scissor_x;
        int64_t y0 = c->scissor_y < 0 ? 0 : (int64_t)c->scissor_y;
        int64_t x1 = (int64_t)c->scissor_x + (int64_t)c->scissor_w;
        int64_t y1 = (int64_t)c->scissor_y + (int64_t)c->scissor_h;
        if (x1 > (int64_t)aw) x1 = (int64_t)aw;
        if (y1 > (int64_t)ah) y1 = (int64_t)ah;
        if (x1 <= x0 || y1 <= y0) return 1;
        sc.left = (LONG)x0; sc.top = (LONG)y0; sc.right = (LONG)x1; sc.bottom = (LONG)y1;
    }

    ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)c->cb_env, 0u, NULL, env, 0u, 0u);
    c->env_dirty = 1;
    FletchWinSkyboxUniforms sky_copy = *sky_u;
    sky_copy.cam_pos[3] = win_active_is_hdr(c) ? 2.0f : 1.0f;
    ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)c->cb_sky, 0u, NULL, &sky_copy, 0u, 0u);
    ID3D11DeviceContext_OMSetRenderTargets(c->ic, 1u, &rtv, dsv);
    D3D11_VIEWPORT vp;
    vp.TopLeftX = 0.0f; vp.TopLeftY = 0.0f; vp.Width = (float)aw; vp.Height = (float)ah;
    vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;
    ID3D11DeviceContext_RSSetViewports(c->ic, 1u, &vp);
    ID3D11DeviceContext_RSSetScissorRects(c->ic, 1u, &sc);
    ID3D11DeviceContext_RSSetState(c->ic, c->rs);
    float bf[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    ID3D11DeviceContext_OMSetBlendState(c->ic, c->blend[0], bf, 0xFFFFFFFFu);
    ID3D11DeviceContext_OMSetDepthStencilState(c->ic, c->ds_sky, 0u);
    ID3D11DeviceContext_IASetInputLayout(c->ic, NULL);
    ID3D11DeviceContext_IASetPrimitiveTopology(c->ic, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_VSSetShader(c->ic, c->vs_sky, NULL, 0u);
    ID3D11DeviceContext_PSSetShader(c->ic, c->ps_sky, NULL, 0u);
    ID3D11Buffer *cbs[2] = { c->cb_env, c->cb_sky };
    ID3D11DeviceContext_PSSetConstantBuffers(c->ic, 1u, 2u, cbs);
    ID3D11DeviceContext_Draw(c->ic, 3u, 0u);
    return 1;
}

int32_t fletch_win_submit_batch_3d_inst(
    uint64_t handle,
    const FletchWinVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const FletchWinDrawCmd *cmds,
    size_t cmd_count,
    const FletchWinInstance3D *instances,
    size_t instance_count,
    const FletchWinUniforms3D *uniforms
) {
    if (handle == 0u) return 0;
    if (vert_count == 0u || index_count == 0u || cmd_count == 0u || instance_count == 0u) return 1;
    if (verts == NULL || indices == NULL || cmds == NULL || instances == NULL || uniforms == NULL || !validate_cmds(index_count, cmds, cmd_count)) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0;
    if (vert_count > SIZE_MAX / sizeof(FletchWinVertex3D)) return 0;
    return win_submit_common(c, 1, verts, vert_count * sizeof(FletchWinVertex3D), (UINT)sizeof(FletchWinVertex3D), indices, index_count, cmds, cmd_count, instances, instance_count, uniforms, NULL, NULL);
}

uint64_t fletch_win_mesh_create(
    uint64_t handle,
    const FletchWinVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
) {
    if (handle == 0u || verts == NULL || indices == NULL) return 0u;
    if (vert_count == 0u || vert_count > UINT32_MAX || index_count < 3u || index_count > UINT32_MAX || (index_count % 3u) != 0u) return 0u;
    if (vert_count > SIZE_MAX / sizeof(FletchWinVertex3D) || index_count > SIZE_MAX / sizeof(uint32_t)) return 0u;
    size_t vb_bytes = vert_count * sizeof(FletchWinVertex3D);
    size_t ib_bytes = index_count * sizeof(uint32_t);
    if (vb_bytes > (size_t)UINT_MAX || ib_bytes > (size_t)UINT_MAX) return 0u;
    for (size_t i = 0u; i < index_count; i++) {
        if ((size_t)indices[i] >= vert_count) return 0u;
    }
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || c->dev == NULL) return 0u;
    D3D11_BUFFER_DESC vbd;
    memset(&vbd, 0, sizeof(vbd));
    vbd.ByteWidth = (UINT)vb_bytes;
    vbd.Usage = D3D11_USAGE_DEFAULT;
    vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA vsd;
    memset(&vsd, 0, sizeof(vsd));
    vsd.pSysMem = verts;
    ID3D11Buffer *vb = NULL;
    if (!win_check_hr(c, ID3D11Device_CreateBuffer(c->dev, &vbd, &vsd, &vb)) || vb == NULL) return 0u;
    D3D11_BUFFER_DESC ibd;
    memset(&ibd, 0, sizeof(ibd));
    ibd.ByteWidth = (UINT)ib_bytes;
    ibd.Usage = D3D11_USAGE_DEFAULT;
    ibd.BindFlags = D3D11_BIND_INDEX_BUFFER;
    D3D11_SUBRESOURCE_DATA isd;
    memset(&isd, 0, sizeof(isd));
    isd.pSysMem = indices;
    ID3D11Buffer *ib = NULL;
    if (!win_check_hr(c, ID3D11Device_CreateBuffer(c->dev, &ibd, &isd, &ib)) || ib == NULL) {
        ID3D11Buffer_Release(vb);
        return 0u;
    }
    uint32_t slot = 0u;
    if (c->mesh_free_len > 0u) {
        slot = c->mesh_free[--c->mesh_free_len];
    } else {
        if (c->mesh_len >= UINT32_MAX) {
            ID3D11Buffer_Release(ib);
            ID3D11Buffer_Release(vb);
            return 0u;
        }
        if (c->mesh_len == c->mesh_cap) {
            if (c->mesh_cap > SIZE_MAX / 2u) {
                ID3D11Buffer_Release(ib);
                ID3D11Buffer_Release(vb);
                return 0u;
            }
            size_t nc = c->mesh_cap == 0u ? 16u : c->mesh_cap * 2u;
            if (nc > SIZE_MAX / sizeof(FletchWinMeshSlot)) {
                ID3D11Buffer_Release(ib);
                ID3D11Buffer_Release(vb);
                return 0u;
            }
            FletchWinMeshSlot *nm = (FletchWinMeshSlot *)realloc(c->meshes, nc * sizeof(FletchWinMeshSlot));
            if (nm == NULL) {
                ID3D11Buffer_Release(ib);
                ID3D11Buffer_Release(vb);
                return 0u;
            }
            memset(nm + c->mesh_cap, 0, (nc - c->mesh_cap) * sizeof(FletchWinMeshSlot));
            c->meshes = nm;
            c->mesh_cap = nc;
        }
        slot = (uint32_t)c->mesh_len++;
        c->meshes[slot].gen = 1u;
    }
    FletchWinMeshSlot *ms = &c->meshes[slot];
    if (ms->gen == 0u) ms->gen = 1u;
    ms->vb = vb;
    ms->ib = ib;
    ms->vb_cap = vert_count * sizeof(FletchWinVertex3D);
    ms->ib_cap = index_count * sizeof(uint32_t);
    ms->vert_count = (uint32_t)vert_count;
    ms->index_count = (uint32_t)index_count;
    ms->alive = 1u;
    return (uint64_t)slot | ((uint64_t)ms->gen << 32u);
}

int32_t fletch_win_mesh_update(
    uint64_t handle,
    uint32_t slot,
    uint32_t gen,
    const FletchWinVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count
) {
    if (handle == 0u || gen == 0u || verts == NULL || indices == NULL) return 0;
    if (vert_count == 0u || vert_count > UINT32_MAX || index_count < 3u || index_count > UINT32_MAX || (index_count % 3u) != 0u) return 0;
    if (vert_count > SIZE_MAX / sizeof(FletchWinVertex3D) || index_count > SIZE_MAX / sizeof(uint32_t)) return 0;
    size_t vb_bytes = vert_count * sizeof(FletchWinVertex3D);
    size_t ib_bytes = index_count * sizeof(uint32_t);
    if (vb_bytes > UINT32_MAX || ib_bytes > UINT32_MAX) return 0;
    for (size_t i = 0u; i < index_count; i++) {
        if ((size_t)indices[i] >= vert_count) return 0;
    }
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->mesh_len) return 0;
    FletchWinMeshSlot *ms = &c->meshes[slot];
    if (!ms->alive || ms->gen != gen) return 0;
    ID3D11Buffer *nvb = NULL;
    ID3D11Buffer *nib = NULL;
    int need_vb = !(ms->vb != NULL && ms->vb_cap >= vb_bytes);
    int need_ib = !(ms->ib != NULL && ms->ib_cap >= ib_bytes);
    if (need_vb) {
        D3D11_BUFFER_DESC bd;
        memset(&bd, 0, sizeof(bd));
        bd.ByteWidth = (UINT)vb_bytes;
        bd.Usage = D3D11_USAGE_DEFAULT;
        bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA sd = { verts, 0u, 0u };
        if (!win_check_hr(c, ID3D11Device_CreateBuffer(c->dev, &bd, &sd, &nvb)) || nvb == NULL) return 0;
    }
    if (need_ib) {
        D3D11_BUFFER_DESC bd;
        memset(&bd, 0, sizeof(bd));
        bd.ByteWidth = (UINT)ib_bytes;
        bd.Usage = D3D11_USAGE_DEFAULT;
        bd.BindFlags = D3D11_BIND_INDEX_BUFFER;
        D3D11_SUBRESOURCE_DATA sd = { indices, 0u, 0u };
        if (!win_check_hr(c, ID3D11Device_CreateBuffer(c->dev, &bd, &sd, &nib)) || nib == NULL) {
            if (nvb != NULL) ID3D11Buffer_Release(nvb);
            return 0;
        }
    }
    if (need_vb) {
        if (ms->vb != NULL) ID3D11Buffer_Release(ms->vb);
        ms->vb = nvb;
        ms->vb_cap = vb_bytes;
    } else {
        D3D11_BOX box = { 0u, 0u, 0u, (UINT)vb_bytes, 1u, 1u };
        ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)ms->vb, 0u, &box, verts, (UINT)vb_bytes, 0u);
    }
    if (need_ib) {
        if (ms->ib != NULL) ID3D11Buffer_Release(ms->ib);
        ms->ib = nib;
        ms->ib_cap = ib_bytes;
    } else {
        D3D11_BOX box = { 0u, 0u, 0u, (UINT)ib_bytes, 1u, 1u };
        ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)ms->ib, 0u, &box, indices, (UINT)ib_bytes, 0u);
    }
    ms->vert_count = (uint32_t)vert_count;
    ms->index_count = (uint32_t)index_count;
    return 1;
}

int32_t fletch_win_mesh_destroy(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->mesh_len) return 0;
    FletchWinMeshSlot *ms = &c->meshes[slot];
    if (!ms->alive || ms->gen != gen) return 0;
    if (ms->ib != NULL) { ID3D11Buffer_Release(ms->ib); ms->ib = NULL; }
    if (ms->vb != NULL) { ID3D11Buffer_Release(ms->vb); ms->vb = NULL; }
    ms->vert_count = 0u;
    ms->index_count = 0u;
    ms->alive = 0u;
    ms->gen = (ms->gen == 0xFFFFFFFFu) ? 1u : (ms->gen + 1u);
    if (c->mesh_free_len == c->mesh_free_cap) {
        if (c->mesh_free_cap > SIZE_MAX / 2u) return 1;
        size_t nc = c->mesh_free_cap == 0u ? 16u : c->mesh_free_cap * 2u;
        if (nc > SIZE_MAX / sizeof(uint32_t)) return 1;
        uint32_t *nf = (uint32_t *)realloc(c->mesh_free, nc * sizeof(uint32_t));
        if (nf == NULL) return 1;
        c->mesh_free = nf;
        c->mesh_free_cap = nc;
    }
    c->mesh_free[c->mesh_free_len++] = slot;
    return 1;
}

int32_t fletch_win_mesh_valid(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->mesh_len) return 0;
    FletchWinMeshSlot *ms = &c->meshes[slot];
    return (ms->alive && ms->gen == gen && ms->vb != NULL && ms->ib != NULL) ? 1 : 0;
}

int32_t fletch_win_submit_mesh_3d(
    uint64_t handle,
    uint32_t mesh_slot,
    uint32_t mesh_gen,
    uint32_t tex_slot,
    uint32_t tex_gen,
    const FletchWinInstance3D *instances,
    size_t instance_count,
    const FletchWinUniforms3D *uniforms
) {
    if (handle == 0u || uniforms == NULL) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0;
    if (instance_count == 0u) return 1;
    if (instances == NULL) return 0;
    if (mesh_gen == 0u || mesh_slot >= c->mesh_len) return 1;
    FletchWinMeshSlot *ms = &c->meshes[mesh_slot];
    if (!ms->alive || ms->gen != mesh_gen || ms->vb == NULL || ms->ib == NULL) return 1;
    FletchWinDrawCmd cmd = { 0u, ms->index_count, tex_slot, tex_gen };
    return win_submit_common(c, 1, NULL, (size_t)ms->vert_count * sizeof(FletchWinVertex3D), (UINT)sizeof(FletchWinVertex3D), NULL, ms->index_count, &cmd, 1u, instances, instance_count, uniforms, ms->vb, ms->ib);
}

int32_t fletch_win_end_frame(uint64_t handle) {
    if (handle == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0;
    if (c->swap != NULL) {
        HRESULT hr = IDXGISwapChain_Present(c->swap, 1u, 0u);
        if (win_hr_device_lost(hr)) {
            c->d3d_ready = 0;
            return 0;
        }
        if (FAILED(hr)) return 0;
    } else if (c->ic != NULL) {
        ID3D11DeviceContext_Flush(c->ic);
        if (c->dev != NULL && FAILED(ID3D11Device_GetDeviceRemovedReason(c->dev))) {
            c->d3d_ready = 0;
            return 0;
        }
    }
    return 1;
}

int32_t fletch_win_offscreen_readback(uint64_t handle, uint8_t *out_rgba, size_t out_len) {
    if (handle == 0u || out_rgba == NULL) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    size_t need = (size_t)c->width * (size_t)c->height * 4u;
    if (!c->d3d_ready || c->color_tex == NULL || out_len < need) return 0;
    if (c->staging_tex == NULL || c->staging_w != c->width || c->staging_h != c->height) {
        if (c->staging_tex != NULL) { ID3D11Texture2D_Release(c->staging_tex); c->staging_tex = NULL; }
        D3D11_TEXTURE2D_DESC sd;
        memset(&sd, 0, sizeof(sd));
        sd.Width = c->width; sd.Height = c->height; sd.MipLevels = 1u; sd.ArraySize = 1u;
        sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM; sd.SampleDesc.Count = 1u;
        sd.Usage = D3D11_USAGE_STAGING; sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        if (!win_check_hr(c, ID3D11Device_CreateTexture2D(c->dev, &sd, NULL, &c->staging_tex))) return 0;
        c->staging_w = c->width; c->staging_h = c->height;
    }
    ID3D11DeviceContext_CopyResource(c->ic, (ID3D11Resource *)c->staging_tex, (ID3D11Resource *)c->color_tex);
    D3D11_MAPPED_SUBRESOURCE map;
    if (!win_check_hr(c, ID3D11DeviceContext_Map(c->ic, (ID3D11Resource *)c->staging_tex, 0u, D3D11_MAP_READ, 0u, &map))) return 0;
    size_t row = (size_t)c->width * 4u;
    const uint8_t *src = (const uint8_t *)map.pData;
    for (uint32_t y = 0u; y < c->height; y++) {
        memcpy(out_rgba + (size_t)y * row, src + (size_t)y * map.RowPitch, row);
    }
    ID3D11DeviceContext_Unmap(c->ic, (ID3D11Resource *)c->staging_tex, 0u);
    return 1;
}

uint64_t fletch_win_shader_create(uint64_t handle, const uint8_t *hlsl_src, size_t hlsl_len) {
    if (handle == 0u || hlsl_src == NULL || hlsl_len == 0u || hlsl_len >= 16u * 1024u * 1024u) return 0u;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready) return 0u;
    char *zsrc = (char *)malloc(hlsl_len + 1u);
    if (zsrc == NULL) return 0u;
    memcpy(zsrc, hlsl_src, hlsl_len);
    zsrc[hlsl_len] = '\0';
    ID3DBlob *vsb = NULL, *psb = NULL;
    int compiled = win_compile_hlsl(zsrc, "vs_main", "vs_5_0", &vsb) &&
                   win_compile_hlsl(zsrc, "ps_main", "ps_5_0", &psb);
    free(zsrc);
    if (!compiled) {
        if (vsb != NULL) ID3D10Blob_Release(vsb);
        if (psb != NULL) ID3D10Blob_Release(psb);
        return 0u;
    }
    ID3D11VertexShader *vs = NULL;
    ID3D11PixelShader *ps = NULL;
    HRESULT hrv = ID3D11Device_CreateVertexShader(c->dev, ID3D10Blob_GetBufferPointer(vsb), ID3D10Blob_GetBufferSize(vsb), NULL, &vs);
    HRESULT hrp = ID3D11Device_CreatePixelShader(c->dev, ID3D10Blob_GetBufferPointer(psb), ID3D10Blob_GetBufferSize(psb), NULL, &ps);
    ID3D10Blob_Release(vsb);
    ID3D10Blob_Release(psb);
    int okv = win_check_hr(c, hrv);
    int okp = win_check_hr(c, hrp);
    if (!okv || !okp || vs == NULL || ps == NULL) {
        if (vs != NULL) ID3D11VertexShader_Release(vs);
        if (ps != NULL) ID3D11PixelShader_Release(ps);
        return 0u;
    }
    uint32_t slot = 0u;
    if (c->sh_free_len > 0u) {
        slot = c->sh_free[--c->sh_free_len];
    } else {
        if (c->sh_len == c->sh_cap) {
            size_t nc = c->sh_cap == 0u ? 8u : c->sh_cap * 2u;
            FletchWinShaderSlot *ns = (FletchWinShaderSlot *)realloc(c->shaders, nc * sizeof(FletchWinShaderSlot));
            if (ns == NULL) {
                ID3D11VertexShader_Release(vs);
                ID3D11PixelShader_Release(ps);
                return 0u;
            }
            memset(ns + c->sh_cap, 0, (nc - c->sh_cap) * sizeof(FletchWinShaderSlot));
            c->shaders = ns; c->sh_cap = nc;
        }
        slot = (uint32_t)c->sh_len++;
        c->shaders[slot].gen = 1u;
    }
    c->shaders[slot].vs = vs;
    c->shaders[slot].ps = ps;
    c->shaders[slot].alive = 1u;
    return (uint64_t)slot | ((uint64_t)c->shaders[slot].gen << 32u);
}

int32_t fletch_win_shader_destroy(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->sh_len) return 0;
    FletchWinShaderSlot *ss = &c->shaders[slot];
    if (!ss->alive || ss->gen != gen) return 0;
    if (ss->ps != NULL) { ID3D11PixelShader_Release(ss->ps); ss->ps = NULL; }
    if (ss->vs != NULL) { ID3D11VertexShader_Release(ss->vs); ss->vs = NULL; }
    ss->alive = 0u;
    ss->gen = (ss->gen == 0xFFFFFFFFu) ? 1u : ss->gen + 1u;
    if (c->sh_free_len == c->sh_free_cap) {
        size_t nc = c->sh_free_cap == 0u ? 8u : c->sh_free_cap * 2u;
        uint32_t *nf = (uint32_t *)realloc(c->sh_free, nc * sizeof(uint32_t));
        if (nf != NULL) { c->sh_free = nf; c->sh_free_cap = nc; }
    }
    if (c->sh_free_len < c->sh_free_cap) c->sh_free[c->sh_free_len++] = slot;
    return 1;
}

int32_t fletch_win_shader_draw_tex_depth(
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
    float dst_h
) {
    if (handle == 0u || gen == 0u || frame_bytes == NULL || frame_len < 32u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (!c->d3d_ready || slot >= c->sh_len) return 0;
    FletchWinShaderSlot *ss = &c->shaders[slot];
    if (!ss->alive || ss->gen != gen) return 0;
    ID3D11RenderTargetView *rtv = NULL;
    ID3D11DepthStencilView *dsv = NULL;
    uint32_t aw = 0u, ah = 0u;
    win_active_target(c, &rtv, &dsv, &aw, &ah);
    if (rtv == NULL || aw == 0u || ah == 0u) return 0;

    int64_t x0 = 0, y0 = 0, x1 = (int64_t)aw, y1 = (int64_t)ah;
    if (c->scissor_enabled) {
        int64_t sx0 = (int64_t)c->scissor_x, sy0 = (int64_t)c->scissor_y;
        int64_t sx1 = sx0 + (int64_t)c->scissor_w, sy1 = sy0 + (int64_t)c->scissor_h;
        if (sx0 > x0) x0 = sx0;
        if (sy0 > y0) y0 = sy0;
        if (sx1 < x1) x1 = sx1;
        if (sy1 < y1) y1 = sy1;
    }
    if (has_dst) {
        if (!isfinite(dst_x) || !isfinite(dst_y) || !isfinite(dst_w) || !isfinite(dst_h) || dst_w <= 0.0f || dst_h <= 0.0f) return 1;
        double clx = fmax(-1000000.0, fmin(1000000.0, (double)dst_x));
        double cly = fmax(-1000000.0, fmin(1000000.0, (double)dst_y));
        double clw = fmin(1000000.0, (double)dst_w);
        double clh = fmin(1000000.0, (double)dst_h);
        int64_t dx0 = (int64_t)clx;
        int64_t dy0 = (int64_t)cly;
        int64_t dx1 = (int64_t)(clx + clw + 0.5);
        int64_t dy1 = (int64_t)(cly + clh + 0.5);
        if (dx0 > x0) x0 = dx0;
        if (dy0 > y0) y0 = dy0;
        if (dx1 < x1) x1 = dx1;
        if (dy1 < y1) y1 = dy1;
    }
    if (x1 <= x0 || y1 <= y0) return 1;
    D3D11_RECT sc;
    sc.left = (LONG)x0; sc.top = (LONG)y0; sc.right = (LONG)x1; sc.bottom = (LONG)y1;

    uint8_t params_buf[4096];
    memset(params_buf, 0, sizeof(params_buf));
    size_t copy_n = (params_bytes != NULL && params_len > 0u) ? (params_len < sizeof(params_buf) ? params_len : sizeof(params_buf)) : 0u;
    if (copy_n > 0u) {
        memcpy(params_buf, params_bytes, copy_n);
    }
    ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)c->cb_sh_frame, 0u, NULL, frame_bytes, 0u, 0u);
    ID3D11DeviceContext_UpdateSubresource(c->ic, (ID3D11Resource *)c->cb_sh_params, 0u, NULL, params_buf, 0u, 0u);

    ID3D11ShaderResourceView *src_srv = c->white_srv;
    ID3D11SamplerState *src_samp = c->samplers[0];
    if (tex_gen != 0u && tex_slot < c->tex_len && !win_is_active_rt_tex(c, tex_slot, tex_gen)) {
        FletchWinTexSlot *ts = &c->tex[tex_slot];
        if (ts->alive && ts->gen == tex_gen && ts->srv != NULL) {
            src_srv = ts->srv;
            src_samp = win_tex_sampler(c, ts);
        }
    }
    ID3D11ShaderResourceView *d_srv = c->dummy_shadow_srv;
    if (depth_gen != 0u && depth_slot < c->tex_len && !win_is_active_rt_tex(c, depth_slot, depth_gen)) {
        FletchWinTexSlot *ds = &c->tex[depth_slot];
        if (ds->alive && ds->gen == depth_gen && ds->is_depth && ds->srv != NULL) {
            d_srv = ds->srv;
        }
    }
    win_unbind_ps_srvs(c);
    ID3D11DeviceContext_OMSetRenderTargets(c->ic, 1u, &rtv, dsv);
    D3D11_VIEWPORT vp;
    vp.TopLeftX = 0.0f; vp.TopLeftY = 0.0f; vp.Width = (float)aw; vp.Height = (float)ah;
    vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;
    ID3D11DeviceContext_RSSetViewports(c->ic, 1u, &vp);
    ID3D11DeviceContext_RSSetScissorRects(c->ic, 1u, &sc);
    ID3D11DeviceContext_RSSetState(c->ic, c->rs);
    float bf[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    uint32_t bm = c->blend_mode < 4u ? c->blend_mode : 0u;
    ID3D11DeviceContext_OMSetBlendState(c->ic, c->blend[bm], bf, 0xFFFFFFFFu);
    ID3D11DeviceContext_OMSetDepthStencilState(c->ic, c->ds2d, 0u);
    ID3D11DeviceContext_IASetInputLayout(c->ic, NULL);
    ID3D11DeviceContext_IASetPrimitiveTopology(c->ic, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_VSSetShader(c->ic, ss->vs, NULL, 0u);
    ID3D11DeviceContext_PSSetShader(c->ic, ss->ps, NULL, 0u);
    ID3D11Buffer *cbs[2] = { c->cb_sh_frame, c->cb_sh_params };
    ID3D11DeviceContext_PSSetConstantBuffers(c->ic, 0u, 2u, cbs);
    ID3D11ShaderResourceView *sh_srv = (!c->shadow_active && c->env3d.shadow_params[0] > 0.5f && c->shadow_srv != NULL) ? c->shadow_srv : c->dummy_shadow_srv;
    ID3D11ShaderResourceView *srvs[3] = { src_srv, d_srv, sh_srv };
    ID3D11SamplerState *smps[3] = { src_samp, c->shadow_sampler, c->shadow_sampler };
    ID3D11DeviceContext_PSSetShaderResources(c->ic, 0u, 3u, srvs);
    ID3D11DeviceContext_PSSetSamplers(c->ic, 0u, 3u, smps);
    ID3D11DeviceContext_Draw(c->ic, 3u, 0u);
    win_unbind_ps_srvs(c);
    return 1;
}

int32_t fletch_win_shader_draw_tex(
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
    float dst_h
) {
    return fletch_win_shader_draw_tex_depth(
        handle, slot, gen, tex_slot, tex_gen, 0u, 0u, frame_bytes, frame_len, params_bytes, params_len,
        has_dst, dst_x, dst_y, dst_w, dst_h
    );
}

int32_t fletch_win_shader_draw(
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
    float dst_h
) {
    return fletch_win_shader_draw_tex(
        handle, slot, gen, 0u, 0u, frame_bytes, frame_len, params_bytes, params_len,
        has_dst, dst_x, dst_y, dst_w, dst_h
    );
}

#ifndef AUDCLNT_E_BUFFER_TOO_LARGE
#define AUDCLNT_E_BUFFER_TOO_LARGE ((HRESULT)0x88890006L)
#endif
#ifndef AUDCLNT_E_BUFFER_OPERATION_PENDING
#define AUDCLNT_E_BUFFER_OPERATION_PENDING ((HRESULT)0x8889000BL)
#endif
#ifndef AUDCLNT_E_BUFFER_ERROR
#define AUDCLNT_E_BUFFER_ERROR ((HRESULT)0x88890018L)
#endif
#ifndef AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM
#define AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM 0x80000000u
#endif
#ifndef AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY
#define AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY 0x08000000u
#endif
#ifndef AUDCLNT_BUFFERFLAGS_SILENT
#define AUDCLNT_BUFFERFLAGS_SILENT 0x2u
#endif

static int win_wasapi_hr_fatal(HRESULT hr) {
    return FAILED(hr) &&
           hr != AUDCLNT_E_BUFFER_TOO_LARGE &&
           hr != AUDCLNT_E_BUFFER_OPERATION_PENDING &&
           hr != AUDCLNT_E_BUFFER_ERROR;
}

static void win_audio_mark_dead_and_clear(FletchWinAudio *a) {
    AcquireSRWLockExclusive(&a->mu);
    InterlockedExchange(&a->audio_live, 0);
    a->read_pos = 0u;
    a->write_pos = 0u;
    a->count_frames = 0u;
    a->hw_pad_frames = 0u;
    ReleaseSRWLockExclusive(&a->mu);
}

static DWORD WINAPI fletch_win_audio_worker(LPVOID arg) {
    FletchWinAudio *a = (FletchWinAudio *)arg;
    HRESULT co_hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    int co_init = (co_hr == S_OK || co_hr == S_FALSE) ? 1 : 0;
    IMMDeviceEnumerator *en = NULL;
    IMMDevice *mm_dev = NULL;
    IAudioClient *client = NULL;
    IAudioRenderClient *render = NULL;
    UINT32 bf = 0u;
    int started = 0;

    if (SUCCEEDED(CoCreateInstance(&kFletchClsidMMDeviceEnumerator, NULL, CLSCTX_ALL, &kFletchIidIMMDeviceEnumerator, (void **)&en)) && en != NULL) {
        if (SUCCEEDED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(en, eRender, eConsole, &mm_dev)) && mm_dev != NULL) {
            if (SUCCEEDED(IMMDevice_Activate(mm_dev, &kFletchIidIAudioClient, CLSCTX_ALL, NULL, (void **)&client)) && client != NULL) {
                WAVEFORMATEXTENSIBLE wf;
                memset(&wf, 0, sizeof(wf));
                wf.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
                wf.Format.nChannels = 2u;
                wf.Format.nSamplesPerSec = a->sample_rate;
                wf.Format.wBitsPerSample = 32u;
                wf.Format.nBlockAlign = 8u;
                wf.Format.nAvgBytesPerSec = a->sample_rate * 8u;
                wf.Format.cbSize = 22u;
                wf.Samples.wValidBitsPerSample = 32u;
                wf.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
                wf.SubFormat = kFletchSubtypeIeeeFloat;
                DWORD stream_flags = AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
                HRESULT init_hr = IAudioClient_Initialize(client, AUDCLNT_SHAREMODE_SHARED, stream_flags, 10000000 / 10, 0, &wf.Format, NULL);
                if (init_hr == E_INVALIDARG) {
                    init_hr = IAudioClient_Initialize(client, AUDCLNT_SHAREMODE_SHARED, 0u, 10000000 / 10, 0, &wf.Format, NULL);
                }
                if (SUCCEEDED(init_hr) &&
                    SUCCEEDED(IAudioClient_GetBufferSize(client, &bf)) && bf > 0u &&
                    SUCCEEDED(IAudioClient_GetService(client, &kFletchIidIAudioRenderClient, (void **)&render)) && render != NULL &&
                    SUCCEEDED(IAudioClient_Start(client))) {
                    started = 1;
                    a->had_live = 1;
                    InterlockedExchange(&a->audio_live, 1);
                }
            }
        }
        IMMDeviceEnumerator_Release(en);
    }

    if (a->init_ev != NULL) {
        SetEvent(a->init_ev);
    }

    if (started) {
        float tmp[2048];
        while (InterlockedCompareExchange(&a->stop_req, 0, 0) == 0) {
            UINT32 pad = 0u;
            HRESULT pad_hr = IAudioClient_GetCurrentPadding(client, &pad);
            if (FAILED(pad_hr)) {
                if (win_wasapi_hr_fatal(pad_hr)) {
                    win_audio_mark_dead_and_clear(a);
                    break;
                }
                WaitForSingleObject(a->stop_ev, 5u);
                continue;
            }
            uint32_t avail = pad < bf ? (bf - pad) : 0u;
            uint32_t take = 0u;
            AcquireSRWLockExclusive(&a->mu);
            a->hw_pad_frames = (uint32_t)pad;
            take = a->count_frames < avail ? a->count_frames : avail;
            if (take > 1024u) take = 1024u;
            if (take > 0u) {
                uint32_t rp = a->read_pos;
                for (uint32_t i = 0u; i < take; i++) {
                    uint32_t src = rp * 2u;
                    tmp[i * 2u] = a->ring[src];
                    tmp[i * 2u + 1u] = a->ring[src + 1u];
                    rp = (rp + 1u) % a->cap_frames;
                }
            }
            ReleaseSRWLockExclusive(&a->mu);

            if (take == 0u) {
                WaitForSingleObject(a->stop_ev, 5u);
                continue;
            }
            BYTE *dst = NULL;
            HRESULT buf_hr = IAudioRenderClient_GetBuffer(render, take, &dst);
            if (SUCCEEDED(buf_hr) && dst != NULL) {
                memcpy(dst, tmp, (size_t)take * 2u * sizeof(float));
                HRESULT rel_hr = IAudioRenderClient_ReleaseBuffer(render, take, 0u);
                if (FAILED(rel_hr)) {
                    if (win_wasapi_hr_fatal(rel_hr)) {
                        win_audio_mark_dead_and_clear(a);
                        break;
                    }
                    WaitForSingleObject(a->stop_ev, 2u);
                    continue;
                }
                AcquireSRWLockExclusive(&a->mu);
                uint32_t adv = take < a->count_frames ? take : a->count_frames;
                a->read_pos = (a->read_pos + adv) % a->cap_frames;
                a->count_frames -= adv;
                a->hw_pad_frames = (uint32_t)pad + take;
                ReleaseSRWLockExclusive(&a->mu);
                if (avail <= take) {
                    WaitForSingleObject(a->stop_ev, 2u);
                }
            } else {
                if (FAILED(buf_hr) && win_wasapi_hr_fatal(buf_hr)) {
                    win_audio_mark_dead_and_clear(a);
                    break;
                }
                WaitForSingleObject(a->stop_ev, 2u);
            }
        }
        (void)IAudioClient_Stop(client);
    }

    if (render != NULL) IAudioRenderClient_Release(render);
    if (client != NULL) IAudioClient_Release(client);
    if (mm_dev != NULL) IMMDevice_Release(mm_dev);
    if (co_init) CoUninitialize();
    return 0u;
}

uint64_t fletch_win_audio_create(uint32_t sample_rate, int32_t headless_null) {
    uint32_t sr = sample_rate == 0u ? 48000u : sample_rate;
    FletchWinAudio *a = (FletchWinAudio *)calloc(1u, sizeof(FletchWinAudio));
    if (a == NULL) return 0u;
    a->sample_rate = sr;
    InitializeSRWLock(&a->mu);
    a->headless = headless_null;
    a->cap_frames = sr;
    a->ring = (float *)calloc((size_t)a->cap_frames * 2u, sizeof(float));
    if (a->ring == NULL) { free(a); return 0u; }

    if (!headless_null) {
        a->init_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
        a->stop_ev = CreateEventW(NULL, TRUE, FALSE, NULL);
        if (a->init_ev != NULL && a->stop_ev != NULL) {
            a->worker = CreateThread(NULL, 0u, fletch_win_audio_worker, a, 0u, NULL);
            if (a->worker != NULL) {
                WaitForSingleObject(a->init_ev, INFINITE);
                if (InterlockedCompareExchange(&a->audio_live, 0, 0) == 0) {
                    InterlockedExchange(&a->stop_req, 1);
                    SetEvent(a->stop_ev);
                    WaitForSingleObject(a->worker, INFINITE);
                    CloseHandle(a->worker);
                    a->worker = NULL;
                    CloseHandle(a->init_ev);
                    a->init_ev = NULL;
                    CloseHandle(a->stop_ev);
                    a->stop_ev = NULL;
                }
            }
        }
        if (a->worker == NULL) {
            if (a->init_ev != NULL) { CloseHandle(a->init_ev); a->init_ev = NULL; }
            if (a->stop_ev != NULL) { CloseHandle(a->stop_ev); a->stop_ev = NULL; }
        }
    }
    return (uint64_t)(uintptr_t)a;
}

void fletch_win_audio_destroy(uint64_t handle) {
    if (handle == 0u) return;
    FletchWinAudio *a = (FletchWinAudio *)(uintptr_t)handle;
    InterlockedExchange(&a->stop_req, 1);
    InterlockedExchange(&a->audio_live, 0);
    if (a->stop_ev != NULL) {
        SetEvent(a->stop_ev);
    }
    if (a->worker != NULL) {
        WaitForSingleObject(a->worker, INFINITE);
        CloseHandle(a->worker);
        a->worker = NULL;
    }
    if (a->init_ev != NULL) { CloseHandle(a->init_ev); a->init_ev = NULL; }
    if (a->stop_ev != NULL) { CloseHandle(a->stop_ev); a->stop_ev = NULL; }
    free(a->ring);
    free(a);
}

uint32_t fletch_win_audio_push(uint64_t handle, const float *pcm, size_t sample_count) {
    if (handle == 0u || pcm == NULL || sample_count < 2u) return 0u;
    FletchWinAudio *a = (FletchWinAudio *)(uintptr_t)handle;
    size_t req_sz = sample_count / 2u;
    uint32_t req = (req_sz > (size_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)req_sz;
    AcquireSRWLockExclusive(&a->mu);
    if (!a->headless && a->had_live && InterlockedCompareExchange(&a->audio_live, 0, 0) == 0) {
        ReleaseSRWLockExclusive(&a->mu);
        return 0u;
    }
    uint32_t space = a->cap_frames - a->count_frames;
    uint32_t take = req < space ? req : space;
    for (uint32_t i = 0u; i < take; i++) {
        uint32_t dst = a->write_pos * 2u;
        a->ring[dst] = pcm[i * 2u];
        a->ring[dst + 1u] = pcm[i * 2u + 1u];
        a->write_pos = (a->write_pos + 1u) % a->cap_frames;
    }
    a->count_frames += take;
    ReleaseSRWLockExclusive(&a->mu);
    return take;
}

uint32_t fletch_win_audio_pull_test(uint64_t handle, float *out_pcm, size_t sample_count) {
    if (handle == 0u || out_pcm == NULL || sample_count < 2u) return 0u;
    FletchWinAudio *a = (FletchWinAudio *)(uintptr_t)handle;
    size_t req_sz = sample_count / 2u;
    uint32_t req = (req_sz > (size_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)req_sz;
    AcquireSRWLockExclusive(&a->mu);
    uint32_t take = req < a->count_frames ? req : a->count_frames;
    for (uint32_t i = 0u; i < take; i++) {
        uint32_t src = a->read_pos * 2u;
        out_pcm[i * 2u] = a->ring[src];
        out_pcm[i * 2u + 1u] = a->ring[src + 1u];
        a->read_pos = (a->read_pos + 1u) % a->cap_frames;
    }
    a->count_frames -= take;
    ReleaseSRWLockExclusive(&a->mu);
    return take;
}

uint32_t fletch_win_audio_queued_frames(uint64_t handle) {
    if (!handle) return 0u;
    FletchWinAudio *a = (FletchWinAudio *)(uintptr_t)handle;
    AcquireSRWLockExclusive(&a->mu);
    if (!a->headless && a->had_live && InterlockedCompareExchange(&a->audio_live, 0, 0) == 0) {
        ReleaseSRWLockExclusive(&a->mu);
        return 0u;
    }
    uint64_t q = (uint64_t)a->count_frames + (uint64_t)a->hw_pad_frames;
    ReleaseSRWLockExclusive(&a->mu);
    return q > (uint64_t)UINT32_MAX ? UINT32_MAX : (uint32_t)q;
}

int32_t fletch_win_audio_is_live(uint64_t handle) {
    if (!handle) return 0;
    FletchWinAudio *a = (FletchWinAudio *)(uintptr_t)handle;
    return InterlockedCompareExchange(&a->audio_live, 0, 0) != 0 ? 1 : 0;
}

static int32_t fletch_win_is_safe_url(const char *url) {
    if (url == NULL) return 0;
    size_t n = strnlen(url, 2049u);
    if (n == 0u || n > 2048u) return 0;
    for (size_t i = 0u; i < n; i++) {
        unsigned char b = (unsigned char)url[i];
        if (b <= 0x20u || b == 0x7Fu || b == '"' || b == '\'' || b == '`') return 0;
    }
    if (n > 7u && _strnicmp(url, "http://", 7u) == 0) return 1;
    if (n > 8u && _strnicmp(url, "https://", 8u) == 0) return 1;
    if (n > 7u && _strnicmp(url, "mailto:", 7u) == 0) return 1;
    return 0;
}

static int32_t fletch_win_is_safe_app_name(const char *name) {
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

int32_t fletch_win_clipboard_get(uint8_t *out_utf8, size_t cap) {
    if (out_utf8 == NULL || cap == 0u) return 0;
    if (!OpenClipboard(NULL)) return 0;
    int32_t out_n = 0;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (h != NULL) {
        const wchar_t *ws = (const wchar_t *)GlobalLock(h);
        if (ws != NULL) {
            size_t wlen_sz = wcslen(ws);
            if (wlen_sz > 0u && wlen_sz <= (size_t)INT_MAX && cap <= (size_t)INT_MAX) {
                int wlen = (int)wlen_sz;
                int needed = WideCharToMultiByte(CP_UTF8, 0u, ws, wlen, NULL, 0, NULL, NULL);
                if (needed > 0 && (size_t)needed <= cap) {
                    int wrote = WideCharToMultiByte(CP_UTF8, 0u, ws, wlen, (char *)out_utf8, needed, NULL, NULL);
                    if (wrote > 0) out_n = (int32_t)wrote;
                }
            }
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return out_n;
}

int32_t fletch_win_clipboard_set(const uint8_t *utf8, size_t len) {
    if (!OpenClipboard(NULL)) return 0;
    EmptyClipboard();
    int wcount = 1;
    if (utf8 != NULL && len > 0u) {
        wcount = MultiByteToWideChar(CP_UTF8, 0u, (const char *)utf8, (int)len, NULL, 0) + 1;
        if (wcount <= 1) { CloseClipboard(); return 0; }
    }
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, (size_t)wcount * sizeof(wchar_t));
    if (hg == NULL) { CloseClipboard(); return 0; }
    wchar_t *dst = (wchar_t *)GlobalLock(hg);
    if (dst == NULL) { GlobalFree(hg); CloseClipboard(); return 0; }
    if (utf8 != NULL && len > 0u) {
        MultiByteToWideChar(CP_UTF8, 0u, (const char *)utf8, (int)len, dst, wcount - 1);
    }
    dst[wcount - 1] = L'\0';
    GlobalUnlock(hg);
    if (SetClipboardData(CF_UNICODETEXT, hg) == NULL) {
        GlobalFree(hg);
        CloseClipboard();
        return 0;
    }
    CloseClipboard();
    return 1;
}

static size_t fletch_win_build_filter_w(const char *spec, wchar_t *out, size_t cap) {
    if (spec == NULL || spec[0] == '\0' || out == NULL || cap < 4u) return 0u;
    size_t pos = 0u;
    const char *p = spec;
    while (*p != '\0' && pos + 8u < cap) {
        const char *semi = strchr(p, ';');
        size_t len = semi ? (size_t)(semi - p) : strlen(p);
        const char *bar = (const char *)memchr(p, '|', len);
        if (bar != NULL) {
            size_t nlen = (size_t)(bar - p);
            const char *exts = bar + 1;
            size_t elen = len - nlen - 1u;
            if (nlen > 0u && elen > 0u) {
                char label[256];
                size_t lcopy = nlen < 255u ? nlen : 255u;
                memcpy(label, p, lcopy);
                label[lcopy] = '\0';
                char pat[512];
                size_t ppos = 0u;
                const char *ep = exts;
                const char *eend = exts + elen;
                while (ep < eend && ppos + 6u < sizeof(pat)) {
                    const char *cm = (const char *)memchr(ep, ',', (size_t)(eend - ep));
                    size_t tok = cm ? (size_t)(cm - ep) : (size_t)(eend - ep);
                    if (tok > 0u) {
                        if (ppos > 0u) pat[ppos++] = ';';
                        if (ep[0] != '*') { pat[ppos++] = '*'; pat[ppos++] = '.'; }
                        size_t tc = tok < (sizeof(pat) - ppos - 1u) ? tok : (sizeof(pat) - ppos - 1u);
                        memcpy(pat + ppos, ep, tc);
                        ppos += tc;
                    }
                    if (!cm) break;
                    ep = cm + 1;
                }
                pat[ppos] = '\0';
                if (ppos > 0u) {
                    int wn = MultiByteToWideChar(CP_UTF8, 0u, label, -1, out + pos, (int)(cap - pos - 2u));
                    if (wn > 1) {
                        size_t save_pos = pos;
                        pos += (size_t)wn;
                        int wp = MultiByteToWideChar(CP_UTF8, 0u, pat, -1, out + pos, (int)(cap - pos - 1u));
                        if (wp > 1) { pos += (size_t)wp; } else { pos = save_pos; }
                    }
                }
            }
        }
        if (!semi) break;
        p = semi + 1;
    }
    if (pos == 0u) return 0u;
    out[pos++] = L'\0';
    return pos;
}

static int32_t fletch_win_file_dialog_impl(
    HWND owner,
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec,
    uint8_t *out_utf8,
    size_t cap
) {
    if (out_utf8 == NULL || cap == 0u) return 0;
    wchar_t file_buf[1024];
    file_buf[0] = L'\0';
    if (default_name != NULL && default_name[0] != '\0') {
        if (MultiByteToWideChar(CP_UTF8, 0u, default_name, -1, file_buf, 1023) <= 0) {
            file_buf[0] = L'\0';
        }
    }
    wchar_t title_buf[256];
    title_buf[0] = L'\0';
    wchar_t dir_buf[1024];
    dir_buf[0] = L'\0';
    wchar_t filter_buf[1024];
    filter_buf[0] = L'\0';
    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = (owner != NULL && IsWindow(owner) && GetWindowThreadProcessId(owner, NULL) == GetCurrentThreadId()) ? owner : NULL;
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = 1024u;
    ofn.Flags = OFN_NOCHANGEDIR | (is_save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (title != NULL && title[0] != '\0') {
        if (MultiByteToWideChar(CP_UTF8, 0u, title, -1, title_buf, 255) > 0) {
            ofn.lpstrTitle = title_buf;
        }
    }
    if (default_dir != NULL && default_dir[0] != '\0') {
        if (MultiByteToWideChar(CP_UTF8, 0u, default_dir, -1, dir_buf, 1023) > 0) {
            ofn.lpstrInitialDir = dir_buf;
        }
    }
    if (fletch_win_build_filter_w(filter_spec, filter_buf, 1024u) > 0u) {
        ofn.lpstrFilter = filter_buf;
        ofn.nFilterIndex = 1u;
    }
    BOOL ok = is_save ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn);
    if (!ok) return 0;
    size_t wlen_sz = wcslen(file_buf);
    if (wlen_sz == 0u || wlen_sz > (size_t)INT_MAX || cap > (size_t)INT_MAX) return 0;
    int wlen = (int)wlen_sz;
    int needed = WideCharToMultiByte(CP_UTF8, 0u, file_buf, wlen, NULL, 0, NULL, NULL);
    if (needed <= 0 || (size_t)needed > cap) return 0;
    int wrote = WideCharToMultiByte(CP_UTF8, 0u, file_buf, wlen, (char *)out_utf8, needed, NULL, NULL);
    return wrote > 0 ? (int32_t)wrote : 0;
}

typedef struct FletchWinSyncDlgJob {
    HWND owner;
    int32_t is_save;
    const char *title;
    const char *default_dir;
    const char *default_name;
    const char *filter_spec;
    uint8_t *out_utf8;
    size_t cap;
    int32_t result;
} FletchWinSyncDlgJob;

static DWORD WINAPI fletch_win_sync_sta_thread(LPVOID param) {
    FletchWinSyncDlgJob *j = (FletchWinSyncDlgJob *)param;
    HRESULT co_hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (SUCCEEDED(co_hr) || co_hr == RPC_E_CHANGED_MODE) {
        j->result = fletch_win_file_dialog_impl(
            j->owner, j->is_save, j->title, j->default_dir, j->default_name, j->filter_spec, j->out_utf8, j->cap
        );
        if (co_hr == S_OK || co_hr == S_FALSE) CoUninitialize();
    }
    return 0;
}

int32_t fletch_win_file_dialog(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec,
    uint8_t *out_utf8,
    size_t cap
) {
    if (out_utf8 == NULL || cap == 0u) return 0;
    HWND owner = (HWND)InterlockedCompareExchangePointer((PVOID volatile *)&g_win_main_hwnd, NULL, NULL);
    HRESULT co_hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (co_hr == S_OK || co_hr == S_FALSE) {
        int32_t n = fletch_win_file_dialog_impl(owner, is_save, title, default_dir, default_name, filter_spec, out_utf8, cap);
        CoUninitialize();
        return n;
    }
    if (co_hr == RPC_E_CHANGED_MODE) {
        FletchWinSyncDlgJob job = { owner, is_save, title, default_dir, default_name, filter_spec, out_utf8, cap, 0 };
        HANDLE th = CreateThread(NULL, 0u, fletch_win_sync_sta_thread, &job, 0u, NULL);
        if (th == NULL) return 0;
        int saw_quit = 0;
        int quit_code = 0;
        for (;;) {
            DWORD w = MsgWaitForMultipleObjects(1u, &th, FALSE, INFINITE, QS_ALLINPUT);
            if (w == WAIT_OBJECT_0) break;
            if (w == WAIT_OBJECT_0 + 1u) {
                MSG msg;
                while (PeekMessageW(&msg, NULL, 0u, 0u, PM_REMOVE)) {
                    if (msg.message == WM_QUIT) {
                        saw_quit = 1;
                        quit_code = (int)msg.wParam;
                        continue;
                    }
                    TranslateMessage(&msg);
                    DispatchMessageW(&msg);
                }
            } else {
                WaitForSingleObject(th, INFINITE);
                break;
            }
        }
        CloseHandle(th);
        if (saw_quit) PostQuitMessage(quit_code);
        return job.result;
    }
    return 0;
}

typedef struct FletchWinDlgJob {
    HWND owner;
    int32_t is_save;
    char title[256];
    char default_dir[1024];
    char default_name[512];
    char filter_spec[1024];
} FletchWinDlgJob;

static volatile LONG g_win_dlg_lock = 0;
static int32_t g_win_dlg_status = 0; // 0=Idle, 1=Pending, 2=Ready, 3=Cancelled
static uint8_t g_win_dlg_path[4096];
static int32_t g_win_dlg_len = 0;

static void fletch_win_dlg_acquire(void) {
    while (InterlockedCompareExchange(&g_win_dlg_lock, 1, 0) != 0) { Sleep(0); }
}

static DWORD WINAPI fletch_win_dlg_thread(LPVOID param) {
    HRESULT co_hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    FletchWinDlgJob *job = (FletchWinDlgJob *)param;
    uint8_t local_buf[4096];
    int32_t n = 0;
    if (co_hr == S_OK || co_hr == S_FALSE || co_hr == RPC_E_CHANGED_MODE) {
        n = fletch_win_file_dialog_impl(
            job->owner, job->is_save, job->title, job->default_dir, job->default_name, job->filter_spec,
            local_buf, sizeof(local_buf)
        );
    }
    free(job);
    if (co_hr == S_OK || co_hr == S_FALSE) CoUninitialize();
    fletch_win_dlg_acquire();
    if (n > 0) {
        size_t cp = (size_t)n < sizeof(g_win_dlg_path) ? (size_t)n : sizeof(g_win_dlg_path);
        memcpy(g_win_dlg_path, local_buf, cp);
        g_win_dlg_len = (int32_t)cp;
        g_win_dlg_status = 2;
    } else {
        g_win_dlg_len = 0;
        g_win_dlg_status = 3;
    }
    InterlockedExchange(&g_win_dlg_lock, 0);
    return 0;
}

int32_t fletch_win_file_dialog_begin(
    int32_t is_save,
    const char *title,
    const char *default_dir,
    const char *default_name,
    const char *filter_spec
) {
    fletch_win_dlg_acquire();
    if (g_win_dlg_status == 1) {
        InterlockedExchange(&g_win_dlg_lock, 0);
        return 0;
    }
    FletchWinDlgJob *job = (FletchWinDlgJob *)calloc(1u, sizeof(FletchWinDlgJob));
    if (job == NULL) {
        InterlockedExchange(&g_win_dlg_lock, 0);
        return 0;
    }
    job->owner = (HWND)InterlockedCompareExchangePointer((PVOID volatile *)&g_win_main_hwnd, NULL, NULL);
    job->is_save = is_save;
    if (title != NULL) { size_t l = strnlen(title, sizeof(job->title) - 1u); memcpy(job->title, title, l); }
    if (default_dir != NULL) { size_t l = strnlen(default_dir, sizeof(job->default_dir) - 1u); memcpy(job->default_dir, default_dir, l); }
    if (default_name != NULL) { size_t l = strnlen(default_name, sizeof(job->default_name) - 1u); memcpy(job->default_name, default_name, l); }
    if (filter_spec != NULL) { size_t l = strnlen(filter_spec, sizeof(job->filter_spec) - 1u); memcpy(job->filter_spec, filter_spec, l); }
    g_win_dlg_status = 1;
    g_win_dlg_len = 0;
    InterlockedExchange(&g_win_dlg_lock, 0);
    HANDLE th = CreateThread(NULL, 0u, fletch_win_dlg_thread, job, 0u, NULL);
    if (th == NULL) {
        free(job);
        fletch_win_dlg_acquire();
        g_win_dlg_status = 0;
        InterlockedExchange(&g_win_dlg_lock, 0);
        return 0;
    }
    CloseHandle(th);
    return 1;
}

int32_t fletch_win_file_dialog_poll(uint8_t *out_utf8, size_t cap, int32_t *out_status, size_t out_status_len) {
    fletch_win_dlg_acquire();
    int32_t st = g_win_dlg_status;
    int32_t wrote = 0;
    if (st == 2) {
        if (out_utf8 != NULL && g_win_dlg_len > 0 && (size_t)g_win_dlg_len <= cap) {
            memcpy(out_utf8, g_win_dlg_path, (size_t)g_win_dlg_len);
            wrote = g_win_dlg_len;
        }
        g_win_dlg_status = 0;
        g_win_dlg_len = 0;
    } else if (st == 3) {
        g_win_dlg_status = 0;
        g_win_dlg_len = 0;
    }
    InterlockedExchange(&g_win_dlg_lock, 0);
    if (out_status != NULL && out_status_len > 0u) *out_status = st;
    return wrote;
}

int32_t fletch_win_shell_open_url(const char *url) {
    if (!fletch_win_is_safe_url(url)) return 0;
    wchar_t wurl[2050];
    int wn = MultiByteToWideChar(CP_UTF8, 0u, url, -1, wurl, 2049);
    if (wn <= 0) return 0;
    INT_PTR r = (INT_PTR)ShellExecuteW(NULL, L"open", wurl, NULL, NULL, SW_SHOWNORMAL);
    return r > 32 ? 1 : 0;
}

int32_t fletch_win_app_data_dir(const char *app_name, uint8_t *out_utf8, size_t cap) {
    if (!fletch_win_is_safe_app_name(app_name) || out_utf8 == NULL || cap == 0u) return 0;
    wchar_t base[1024];
    DWORD bn = GetEnvironmentVariableW(L"APPDATA", base, 1024u);
    if (bn == 0u || bn >= 1024u) return 0;
    wchar_t leaf[256];
    if (MultiByteToWideChar(CP_UTF8, 0u, app_name, -1, leaf, 255) <= 0) return 0;
    wchar_t full[1400];
    size_t blen = wcslen(base);
    size_t llen = wcslen(leaf);
    if (blen == 0u || llen == 0u || blen + 1u + llen >= 1400u) return 0;
    memcpy(full, base, blen * sizeof(wchar_t));
    full[blen] = L'\\';
    memcpy(full + blen + 1u, leaf, (llen + 1u) * sizeof(wchar_t));
    int needed = WideCharToMultiByte(CP_UTF8, 0u, full, -1, NULL, 0, NULL, NULL);
    if (needed <= 1 || (size_t)(needed - 1) > cap) return 0;
    WideCharToMultiByte(CP_UTF8, 0u, full, -1, (char *)out_utf8, (int)cap, NULL, NULL);
    return (int32_t)(needed - 1);
}

int32_t fletch_win_poll_dropped_file(uint64_t handle, uint8_t *out_utf8, size_t cap) {
    if (handle == 0u || out_utf8 == NULL || cap == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    if (c->drop_count == 0u) return 0;
    const char *p = c->drop_paths[c->drop_head];
    size_t len = strnlen(p, 1023u);
    size_t cp = len < cap ? len : cap;
    if (cp > 0u) memcpy(out_utf8, p, cp);
    c->drop_head = (c->drop_head + 1u) % 32u;
    c->drop_count -= 1u;
    return (int32_t)cp;
}

static size_t win_utf8_trunc_len(const char *s, size_t total_len, size_t max_bytes) {
    size_t n = total_len < max_bytes ? total_len : max_bytes;
    if (n < total_len && n > 0u) {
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

static uint32_t win_utf8_snap_cursor(const char *s, size_t len, size_t cur) {
    size_t c = cur < len ? cur : len;
    while (c > 0u && c < len && (((uint8_t)s[c]) & 0xC0u) == 0x80u) {
        c -= 1u;
    }
    return (uint32_t)c;
}

int32_t fletch_win_get_ime_preedit(uint64_t handle, uint8_t *out_utf8, size_t cap, uint32_t *cursor_out, size_t cursor_out_len) {
    if (cursor_out != NULL && cursor_out_len > 0u) *cursor_out = 0u;
    if (handle == 0u || out_utf8 == NULL || cap == 0u) return 0;
    FletchWinCtx *c = (FletchWinCtx *)(uintptr_t)handle;
    size_t len = strnlen(c->ime_preedit, sizeof(c->ime_preedit) - 1u);
    if (len == 0u) return 0;
    size_t cp = win_utf8_trunc_len(c->ime_preedit, len, cap);
    if (cp > 0u) memcpy(out_utf8, c->ime_preedit, cp);
    if (cursor_out != NULL && cursor_out_len > 0u) {
        *cursor_out = win_utf8_snap_cursor(c->ime_preedit, cp, (size_t)c->ime_cursor);
    }
    return (int32_t)cp;
}

#else

uint64_t fletch_win_offscreen_create(uint32_t w, uint32_t h) { (void)w; (void)h; return 0u; }
uint64_t fletch_win_window_create(const char *t, uint32_t w, uint32_t h) { (void)t; (void)w; (void)h; return 0u; }
void fletch_win_destroy(uint64_t h) { (void)h; }
uint32_t fletch_win_width(uint64_t h) { (void)h; return 0u; }
uint32_t fletch_win_height(uint64_t h) { (void)h; return 0u; }
uint64_t fletch_win_now_ns(void) { return 0u; }
int32_t fletch_win_d3d_is_active(uint64_t h) { (void)h; return 0; }
int32_t fletch_win_d3d_is_warp(uint64_t h) { (void)h; return 0; }
uint32_t fletch_win_poll_events(uint64_t h, FletchWinEvent *e, size_t c) { (void)h; (void)e; (void)c; return 0u; }
uint32_t fletch_win_poll_gamepads(FletchWinGamepad *p, size_t c) { (void)p; (void)c; return 0u; }
int32_t fletch_win_set_gamepad_vibration(uint64_t h, uint32_t p, float l, float r, float d) { (void)h; (void)p; (void)l; (void)r; (void)d; return 0; }
uint64_t fletch_win_tex_create(uint64_t h, uint32_t w, uint32_t ht, const uint8_t *r, size_t l) { (void)h; (void)w; (void)ht; (void)r; (void)l; return 0u; }
uint64_t fletch_win_tex_create_srgb(uint64_t h, uint32_t w, uint32_t ht, const uint8_t *r, size_t l) { (void)h; (void)w; (void)ht; (void)r; (void)l; return 0u; }
int32_t fletch_win_supports_compressed_texture(uint64_t h, uint32_t f) { (void)h; (void)f; return 0; }
uint64_t fletch_win_tex_create_compressed(uint64_t h, uint32_t w, uint32_t ht, uint32_t f, uint32_t mc, const uint8_t *mb, size_t tl, const uint64_t *mo, size_t ol, const uint64_t *ms, size_t sl) { (void)h; (void)w; (void)ht; (void)f; (void)mc; (void)mb; (void)tl; (void)mo; (void)ol; (void)ms; (void)sl; return 0u; }
int32_t fletch_win_tex_update(uint64_t h, uint32_t s, uint32_t g, const uint8_t *r, size_t l) { (void)h; (void)s; (void)g; (void)r; (void)l; return 0; }
int32_t fletch_win_tex_update_rec(uint64_t h, uint32_t s, uint32_t g, uint32_t x, uint32_t y, uint32_t w, uint32_t ht, const uint8_t *r, size_t l) { (void)h; (void)s; (void)g; (void)x; (void)y; (void)w; (void)ht; (void)r; (void)l; return 0; }
void fletch_win_tex_set_filter(uint64_t h, uint32_t s, uint32_t g, uint32_t f) { (void)h; (void)s; (void)g; (void)f; }
void fletch_win_tex_set_wrap(uint64_t h, uint32_t s, uint32_t g, uint32_t w) { (void)h; (void)s; (void)g; (void)w; }
void fletch_win_tex_set_anisotropy(uint64_t h, uint32_t s, uint32_t g, uint32_t a) { (void)h; (void)s; (void)g; (void)a; }
int32_t fletch_win_tex_gen_mipmaps(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
int32_t fletch_win_tex_destroy(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
int32_t fletch_win_tex_valid(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
uint64_t fletch_win_rt_create(uint64_t h, uint32_t w, uint32_t ht) { (void)h; (void)w; (void)ht; return 0u; }
uint64_t fletch_win_rt_create_msaa(uint64_t h, uint32_t w, uint32_t ht, uint32_t smp) { (void)h; (void)w; (void)ht; (void)smp; return 0u; }
uint64_t fletch_win_rt_create_ex(uint64_t h, uint32_t w, uint32_t ht, uint32_t smp, int32_t hdr) { (void)h; (void)w; (void)ht; (void)smp; (void)hdr; return 0u; }
uint64_t fletch_win_rt_tex_packed(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0u; }
uint64_t fletch_win_rt_depth_tex_packed(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0u; }
int32_t fletch_win_rt_copy_depth(uint64_t h, uint32_t ss, uint32_t sg, uint32_t ds, uint32_t dg) { (void)h; (void)ss; (void)sg; (void)ds; (void)dg; return 0; }
int32_t fletch_win_rt_destroy(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
int32_t fletch_win_rt_valid(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
int32_t fletch_win_rt_begin(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
int32_t fletch_win_rt_end(uint64_t h) { (void)h; return 0; }
void fletch_win_rt_pop_discard(uint64_t h) { (void)h; }
void fletch_win_set_blend_mode(uint64_t h, uint32_t m) { (void)h; (void)m; }
void fletch_win_set_render_state_3d(uint64_t h, uint32_t dt, uint32_t dw, uint32_t cm) { (void)h; (void)dt; (void)dw; (void)cm; }
void fletch_win_set_scissor(uint64_t h, int32_t e, int32_t x, int32_t y, int32_t w, int32_t ht) { (void)h; (void)e; (void)x; (void)y; (void)w; (void)ht; }
void fletch_win_set_cursor_visible(uint64_t h, int32_t v) { (void)h; (void)v; }
void fletch_win_set_cursor_locked(uint64_t h, int32_t l) { (void)h; (void)l; }
void fletch_win_set_mouse_cursor(uint64_t h, uint32_t c) { (void)h; (void)c; }
float fletch_win_backing_scale(uint64_t h) { (void)h; return 1.0f; }
void fletch_win_set_title(uint64_t h, const char *t) { (void)h; (void)t; }
void fletch_win_set_size(uint64_t h, uint32_t w, uint32_t ht) { (void)h; (void)w; (void)ht; }
void fletch_win_toggle_fullscreen(uint64_t h) { (void)h; }
int32_t fletch_win_clear_active(uint64_t h, uint8_t r, uint8_t g, uint8_t b, uint8_t a) { (void)h; (void)r; (void)g; (void)b; (void)a; return 0; }
int32_t fletch_win_offscreen_readback(uint64_t h, uint8_t *o, size_t l) { (void)h; (void)o; (void)l; return 0; }
uint64_t fletch_win_shader_create(uint64_t h, const uint8_t *s, size_t l) { (void)h; (void)s; (void)l; return 0u; }
int32_t fletch_win_shader_destroy(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
int32_t fletch_win_shader_draw(uint64_t h, uint32_t s, uint32_t g, const uint8_t *f, size_t fl, const uint8_t *p, size_t pl, int32_t hd, float x, float y, float w, float ht) { (void)h; (void)s; (void)g; (void)f; (void)fl; (void)p; (void)pl; (void)hd; (void)x; (void)y; (void)w; (void)ht; return 0; }
int32_t fletch_win_shader_draw_tex(uint64_t h, uint32_t s, uint32_t g, uint32_t ts, uint32_t tg, const uint8_t *f, size_t fl, const uint8_t *p, size_t pl, int32_t hd, float x, float y, float w, float ht) { (void)h; (void)s; (void)g; (void)ts; (void)tg; (void)f; (void)fl; (void)p; (void)pl; (void)hd; (void)x; (void)y; (void)w; (void)ht; return 0; }
int32_t fletch_win_shader_draw_tex_depth(uint64_t h, uint32_t s, uint32_t g, uint32_t ts, uint32_t tg, uint32_t ds, uint32_t dg, const uint8_t *f, size_t fl, const uint8_t *p, size_t pl, int32_t hd, float x, float y, float w, float ht) { (void)h; (void)s; (void)g; (void)ts; (void)tg; (void)ds; (void)dg; (void)f; (void)fl; (void)p; (void)pl; (void)hd; (void)x; (void)y; (void)w; (void)ht; return 0; }
int32_t fletch_win_begin_frame(uint64_t h, uint8_t r, uint8_t g, uint8_t b, uint8_t a) { (void)h; (void)r; (void)g; (void)b; (void)a; return 0; }
int32_t fletch_win_submit_batch(uint64_t h, const FletchWinVertex2D *v, size_t vc, const uint32_t *i, size_t ic, const FletchWinDrawCmd *c, size_t cc) { (void)h; (void)v; (void)vc; (void)i; (void)ic; (void)c; (void)cc; return 0; }
int32_t fletch_win_submit_batch_3d(uint64_t h, const FletchWinVertex3D *v, size_t vc, const uint32_t *i, size_t ic, const FletchWinDrawCmd *c, size_t cc, const FletchWinUniforms3D *u) { (void)h; (void)v; (void)vc; (void)i; (void)ic; (void)c; (void)cc; (void)u; return 0; }
int32_t fletch_win_shadow_begin(uint64_t h, uint32_t ms, const FletchWinEnvShadowUniforms *e) { (void)h; (void)ms; (void)e; return 0; }
int32_t fletch_win_shadow_end(uint64_t h) { (void)h; return 0; }
void fletch_win_shadow_clear(uint64_t h) { (void)h; }
void fletch_win_set_env_3d(uint64_t h, const FletchWinEnvShadowUniforms *e) { (void)h; (void)e; }
void fletch_win_set_ext_3d(uint64_t h, const FletchWinExt3DUniforms *e) { (void)h; (void)e; }
int32_t fletch_win_begin_shadow_cascade_3d(uint64_t h, uint32_t c, uint32_t ms, const FletchWinEnvShadowUniforms *e) { (void)h; (void)c; (void)ms; (void)e; return 0; }
uint64_t fletch_win_shader3d_create(uint64_t h, const uint8_t *s, size_t l) { (void)h; (void)s; (void)l; return 0u; }
int32_t fletch_win_shader3d_destroy(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
int32_t fletch_win_set_custom_shader_3d(uint64_t h, uint32_t s, uint32_t g, uint32_t as, uint32_t ag, const FletchWinShader3DScene *sc, const uint8_t *p, size_t pl) { (void)h; (void)s; (void)g; (void)as; (void)ag; (void)sc; (void)p; (void)pl; return 0; }
void fletch_win_set_custom_shader_3d_slot(uint64_t h, uint32_t i, uint32_t s, uint32_t g) { (void)h; (void)i; (void)s; (void)g; }
void fletch_win_clear_custom_shader_3d(uint64_t h) { (void)h; }
void fletch_win_set_material_maps(uint64_t h, uint32_t ns, uint32_t ng, uint32_t ms, uint32_t mg, uint32_t es, uint32_t eg) { (void)h; (void)ns; (void)ng; (void)ms; (void)mg; (void)es; (void)eg; }
int32_t fletch_win_draw_skybox_3d(uint64_t h, const FletchWinSkyboxUniforms *s, const FletchWinEnvShadowUniforms *e) { (void)h; (void)s; (void)e; return 0; }
int32_t fletch_win_submit_batch_3d_inst(uint64_t h, const FletchWinVertex3D *v, size_t vc, const uint32_t *i, size_t ic, const FletchWinDrawCmd *c, size_t cc, const FletchWinInstance3D *ins, size_t inc, const FletchWinUniforms3D *u) { (void)h; (void)v; (void)vc; (void)i; (void)ic; (void)c; (void)cc; (void)ins; (void)inc; (void)u; return 0; }
uint64_t fletch_win_mesh_create(uint64_t h, const FletchWinVertex3D *v, size_t vc, const uint32_t *i, size_t ic) { (void)h; (void)v; (void)vc; (void)i; (void)ic; return 0u; }
int32_t fletch_win_mesh_update(uint64_t h, uint32_t s, uint32_t g, const FletchWinVertex3D *v, size_t vc, const uint32_t *i, size_t ic) { (void)h; (void)s; (void)g; (void)v; (void)vc; (void)i; (void)ic; return 0; }
int32_t fletch_win_mesh_destroy(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
int32_t fletch_win_mesh_valid(uint64_t h, uint32_t s, uint32_t g) { (void)h; (void)s; (void)g; return 0; }
int32_t fletch_win_submit_mesh_3d(uint64_t h, uint32_t ms, uint32_t mg, uint32_t ts, uint32_t tg, const FletchWinInstance3D *ins, size_t inc, const FletchWinUniforms3D *u) { (void)h; (void)ms; (void)mg; (void)ts; (void)tg; (void)ins; (void)inc; (void)u; return 0; }
int32_t fletch_win_end_frame(uint64_t h) { (void)h; return 0; }
uint64_t fletch_win_audio_create(uint32_t sr, int32_t hl) { (void)sr; (void)hl; return 0u; }
void fletch_win_audio_destroy(uint64_t h) { (void)h; }
uint32_t fletch_win_audio_push(uint64_t h, const float *p, size_t s) { (void)h; (void)p; (void)s; return 0u; }
uint32_t fletch_win_audio_pull_test(uint64_t h, float *o, size_t s) { (void)h; (void)o; (void)s; return 0u; }
uint32_t fletch_win_audio_queued_frames(uint64_t h) { (void)h; return 0u; }
int32_t fletch_win_audio_is_live(uint64_t h) { (void)h; return 0; }
int32_t fletch_win_clipboard_get(uint8_t *o, size_t c) { (void)o; (void)c; return 0; }
int32_t fletch_win_clipboard_set(const uint8_t *u, size_t l) { (void)u; (void)l; return 0; }
int32_t fletch_win_file_dialog(int32_t s, const char *t, const char *d, const char *n, const char *f, uint8_t *o, size_t c) { (void)s; (void)t; (void)d; (void)n; (void)f; (void)o; (void)c; return 0; }
int32_t fletch_win_file_dialog_begin(int32_t s, const char *t, const char *d, const char *n, const char *f) { (void)s; (void)t; (void)d; (void)n; (void)f; return 0; }
int32_t fletch_win_file_dialog_poll(uint8_t *o, size_t c, int32_t *st, size_t sl) { (void)o; (void)c; if (st && sl > 0u) *st = 0; return 0; }
int32_t fletch_win_shell_open_url(const char *u) { (void)u; return 0; }
int32_t fletch_win_app_data_dir(const char *a, uint8_t *o, size_t c) { (void)a; (void)o; (void)c; return 0; }
int32_t fletch_win_poll_dropped_file(uint64_t h, uint8_t *o, size_t c) { (void)h; (void)o; (void)c; return 0; }
int32_t fletch_win_get_ime_preedit(uint64_t h, uint8_t *o, size_t c, uint32_t *cu, size_t cl) { (void)h; (void)o; (void)c; if (cu && cl > 0u) *cu = 0u; return 0; }

#endif // _WIN32
