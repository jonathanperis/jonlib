#if !__has_feature(objc_arc)
#error "pkg/jonlib_mac requires -fobjc-arc"
#endif

#import <AppKit/AppKit.h>
#import <AudioToolbox/AudioToolbox.h>
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <dispatch/dispatch.h>
#include <mach/mach_time.h>
#include <os/lock.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "jonlib_mac.h"

#define JONLIB_EV_CAP 512u
#define JONLIB_TEX_INIT_CAP 32u
#define JONLIB_RING_SLOTS 3

static const char *const kJonlibMetalShaderSource =
    "#include <metal_stdlib>\n"
    "using namespace metal;\n"
    "\n"
    "struct JonlibVertex2D {\n"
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
    "struct JonlibUniforms {\n"
    "    float viewport_w;\n"
    "    float viewport_h;\n"
    "    float pad0;\n"
    "    float pad1;\n"
    "};\n"
    "\n"
    "struct JonlibVertex3D {\n"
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
    "struct JonlibUniforms3D {\n"
    "    float mvp[16];\n"
    "    float4 light_dir;\n"
    "    float4 light_color;\n"
    "    float ambient;\n"
    "    float intensity;\n"
    "    float pad0;\n"
    "    float pad1;\n"
    "};\n"
    "\n"
    "struct Varyings {\n"
    "    float4 position [[position]];\n"
    "    float2 uv;\n"
    "    float4 color;\n"
    "};\n"
    "\n"
    "vertex Varyings jonlib_vs(\n"
    "    uint vid [[vertex_id]],\n"
    "    device const JonlibVertex2D *verts [[buffer(0)]],\n"
    "    constant JonlibUniforms &u [[buffer(1)]]\n"
    ") {\n"
    "    JonlibVertex2D v = verts[vid];\n"
    "    Varyings out;\n"
    "    float nx = (v.px / u.viewport_w) * 2.0f - 1.0f;\n"
    "    float ny = 1.0f - (v.py / u.viewport_h) * 2.0f;\n"
    "    out.position = float4(nx, ny, 0.0f, 1.0f);\n"
    "    out.uv = float2(v.u, v.v);\n"
    "    out.color = float4(float(v.r), float(v.g), float(v.b), float(v.a)) * (1.0f / 255.0f);\n"
    "    return out;\n"
    "}\n"
    "\n"
    "vertex Varyings jonlib_vs_3d(\n"
    "    uint vid [[vertex_id]],\n"
    "    device const JonlibVertex3D *verts [[buffer(0)]],\n"
    "    constant JonlibUniforms3D &u [[buffer(1)]]\n"
    ") {\n"
    "    JonlibVertex3D v = verts[vid];\n"
    "    float4x4 mvp = float4x4(\n"
    "        float4(u.mvp[0], u.mvp[1], u.mvp[2], u.mvp[3]),\n"
    "        float4(u.mvp[4], u.mvp[5], u.mvp[6], u.mvp[7]),\n"
    "        float4(u.mvp[8], u.mvp[9], u.mvp[10], u.mvp[11]),\n"
    "        float4(u.mvp[12], u.mvp[13], u.mvp[14], u.mvp[15])\n"
    "    );\n"
    "    Varyings out;\n"
    "    out.position = mvp * float4(v.px, v.py, v.pz, 1.0f);\n"
    "    out.uv = float2(v.u, v.v);\n"
    "    float3 n = float3(v.nx, v.ny, v.nz);\n"
    "    float nlen = length(n);\n"
    "    float3 nn = (nlen > 1e-8f) ? (n / nlen) : float3(0.0f);\n"
    "    float3 ldir = u.light_dir.xyz;\n"
    "    float llen = length(ldir);\n"
    "    float3 ln = (llen > 1e-8f) ? (ldir / llen) : float3(0.0f);\n"
    "    float ndl = max(dot(nn, ln), 0.0f);\n"
    "    float factor = clamp(u.ambient + u.intensity * ndl, 0.0f, 1.0f);\n"
    "    float3 base_rgb = float3(float(v.r), float(v.g), float(v.b)) * (1.0f / 255.0f);\n"
    "    out.color = float4(clamp(base_rgb * u.light_color.xyz * factor, 0.0f, 1.0f), float(v.a) * (1.0f / 255.0f));\n"
    "    return out;\n"
    "}\n"
    "\n"
    "fragment float4 jonlib_fs(\n"
    "    Varyings in [[stage_in]],\n"
    "    texture2d<float> tex [[texture(0)]]\n"
    ") {\n"
    "    constexpr sampler s(filter::nearest, address::clamp_to_edge, coord::normalized);\n"
    "    return tex.sample(s, in.uv) * in.color;\n"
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
        default: return -1;
    }
}

typedef struct JonlibTexSlot {
    __strong id<MTLTexture> tex;
    uint32_t gen;
    uint32_t alive;
} JonlibTexSlot;

@interface JonlibMacCtx : NSObject <NSWindowDelegate> {
@public
    id<MTLDevice> device;
    id<MTLCommandQueue> queue;
    id<MTLRenderPipelineState> pipeline;
    id<MTLRenderPipelineState> pipeline3d;
    id<MTLDepthStencilState> depthState2d;
    id<MTLDepthStencilState> depthState3d;
    id<MTLTexture> whiteTex;
    id<MTLTexture> offscreenTex;
    id<MTLTexture> depthTex;
    id<MTLCommandBuffer> currentCmdBuf;
    id<MTLCommandBuffer> lastSubmittedCmdBuf;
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
    uint32_t width;
    uint32_t height;
    float scale;
    MTLClearColor clearColor;
    NSEventModifierFlags prevMods;

    id<MTLBuffer> vbuf[JONLIB_RING_SLOTS];
    uint8_t *vbufPtr[JONLIB_RING_SLOTS];
    size_t vbufCap[JONLIB_RING_SLOTS];
    size_t vbufOff[JONLIB_RING_SLOTS];
    id<MTLBuffer> ibuf[JONLIB_RING_SLOTS];
    uint8_t *ibufPtr[JONLIB_RING_SLOTS];
    size_t ibufCap[JONLIB_RING_SLOTS];
    size_t ibufOff[JONLIB_RING_SLOTS];
    id<MTLBuffer> vbuf3d[JONLIB_RING_SLOTS];
    size_t vbuf3dCap[JONLIB_RING_SLOTS];
    size_t vbuf3dOff[JONLIB_RING_SLOTS];
    id<MTLBuffer> ibuf3d[JONLIB_RING_SLOTS];
    size_t ibuf3dCap[JONLIB_RING_SLOTS];
    size_t ibuf3dOff[JONLIB_RING_SLOTS];

    size_t stagedVStart;
    size_t stagedIStart;
    uint32_t stagedVertCount;
    uint32_t stagedIndexCount;
    JonlibDrawCmd *stagedCmds;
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

    JonlibTexSlot *texSlots;
    size_t texLen;
    size_t texCap;
    uint32_t *texFree;
    size_t texFreeLen;
    size_t texFreeCap;

    JonlibMacEvent events[JONLIB_EV_CAP];
    uint32_t evHead;
    uint32_t evTail;
    uint32_t evCount;
}
- (void)pushEventKind:(uint32_t)kind code:(uint32_t)code a:(float)a b:(float)b;
@end

@interface JonlibMetalView : NSView {
@public
    __weak JonlibMacCtx *ctx;
}
@end

@implementation JonlibMacCtx

- (void)pushEventKind:(uint32_t)kind code:(uint32_t)code a:(float)a b:(float)b {
    if (evCount >= JONLIB_EV_CAP) {
        return;
    }
    JonlibMacEvent ev;
    ev.kind = kind;
    ev.code = code;
    ev.a = a;
    ev.b = b;
    events[evTail] = ev;
    evTail = (evTail + 1u) % JONLIB_EV_CAP;
    evCount += 1u;
}

- (BOOL)windowShouldClose:(NSWindow *)sender {
    (void)sender;
    [self pushEventKind:JONLIB_EV_CLOSE code:0u a:0.0f b:0.0f];
    return NO;
}

- (void)windowDidResize:(NSNotification *)notification {
    (void)notification;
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
    [self pushEventKind:JONLIB_EV_RESIZE code:0u a:(float)newW b:(float)newH];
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
    free(stagedCmds);
    stagedCmds = NULL;
}

@end

@implementation JonlibMetalView

- (BOOL)wantsUpdateLayer {
    return YES;
}

- (CALayer *)makeBackingLayer {
    CAMetalLayer *layer = [CAMetalLayer layer];
    layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    layer.framebufferOnly = YES;
    return layer;
}

- (BOOL)acceptsFirstResponder {
    return YES;
}

- (NSPoint)toTopLeft:(NSEvent *)event {
    NSPoint loc = [self convertPoint:event.locationInWindow fromView:nil];
    NSRect bounds = self.bounds;
    return NSMakePoint(loc.x, bounds.size.height - loc.y);
}

- (void)keyDown:(NSEvent *)event {
    if (event.isARepeat) {
        return;
    }
    JonlibMacCtx *c = ctx;
    if (c == nil) {
        return;
    }
    int32_t key = map_mac_keycode(event.keyCode);
    if (key >= 0) {
        [c pushEventKind:JONLIB_EV_KEY_DOWN code:(uint32_t)key a:0.0f b:0.0f];
    }
}

- (void)keyUp:(NSEvent *)event {
    JonlibMacCtx *c = ctx;
    if (c == nil) {
        return;
    }
    int32_t key = map_mac_keycode(event.keyCode);
    if (key >= 0) {
        [c pushEventKind:JONLIB_EV_KEY_UP code:(uint32_t)key a:0.0f b:0.0f];
    }
}

- (void)flagsChanged:(NSEvent *)event {
    JonlibMacCtx *c = ctx;
    if (c == nil) {
        return;
    }
    NSEventModifierFlags mods = event.modifierFlags;
    NSEventModifierFlags diff = mods ^ c->prevMods;
    c->prevMods = mods;
    if (diff == 0) {
        return;
    }
    int32_t key = map_mac_keycode(event.keyCode);
    if (key < 0) {
        return;
    }
    BOOL down = NO;
    if (diff & NSEventModifierFlagShift) {
        down = (mods & NSEventModifierFlagShift) != 0;
    } else if (diff & NSEventModifierFlagControl) {
        down = (mods & NSEventModifierFlagControl) != 0;
    } else if (diff & NSEventModifierFlagOption) {
        down = (mods & NSEventModifierFlagOption) != 0;
    } else if (diff & NSEventModifierFlagCommand) {
        down = (mods & NSEventModifierFlagCommand) != 0;
    } else {
        return;
    }
    [c pushEventKind:(down ? JONLIB_EV_KEY_DOWN : JONLIB_EV_KEY_UP) code:(uint32_t)key a:0.0f b:0.0f];
}

- (void)mouseDown:(NSEvent *)event {
    JonlibMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    [c pushEventKind:JONLIB_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
    [c pushEventKind:JONLIB_EV_MOUSE_DOWN code:0u a:(float)p.x b:(float)p.y];
}

- (void)mouseUp:(NSEvent *)event {
    JonlibMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    [c pushEventKind:JONLIB_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
    [c pushEventKind:JONLIB_EV_MOUSE_UP code:0u a:(float)p.x b:(float)p.y];
}

- (void)rightMouseDown:(NSEvent *)event {
    JonlibMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    [c pushEventKind:JONLIB_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
    [c pushEventKind:JONLIB_EV_MOUSE_DOWN code:1u a:(float)p.x b:(float)p.y];
}

- (void)rightMouseUp:(NSEvent *)event {
    JonlibMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    [c pushEventKind:JONLIB_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
    [c pushEventKind:JONLIB_EV_MOUSE_UP code:1u a:(float)p.x b:(float)p.y];
}

- (void)otherMouseDown:(NSEvent *)event {
    JonlibMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    uint32_t btn = (uint32_t)(event.buttonNumber < 5 ? event.buttonNumber : 4);
    [c pushEventKind:JONLIB_EV_MOUSE_DOWN code:btn a:(float)p.x b:(float)p.y];
}

- (void)otherMouseUp:(NSEvent *)event {
    JonlibMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    uint32_t btn = (uint32_t)(event.buttonNumber < 5 ? event.buttonNumber : 4);
    [c pushEventKind:JONLIB_EV_MOUSE_UP code:btn a:(float)p.x b:(float)p.y];
}

- (void)mouseMoved:(NSEvent *)event {
    JonlibMacCtx *c = ctx;
    if (c == nil) return;
    NSPoint p = [self toTopLeft:event];
    [c pushEventKind:JONLIB_EV_MOUSE_MOVE code:0u a:(float)p.x b:(float)p.y];
}

- (void)mouseDragged:(NSEvent *)event {
    [self mouseMoved:event];
}

- (void)rightMouseDragged:(NSEvent *)event {
    [self mouseMoved:event];
}

- (void)scrollWheel:(NSEvent *)event {
    JonlibMacCtx *c = ctx;
    if (c == nil) return;
    [c pushEventKind:JONLIB_EV_MOUSE_WHEEL
                code:0u
                   a:(float)event.scrollingDeltaX
                   b:(float)event.scrollingDeltaY];
}

@end

static BOOL init_metal_common(JonlibMacCtx *ctx, MTLPixelFormat colorFormat) {
    id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
    if (dev == nil) {
        return NO;
    }
    id<MTLCommandQueue> q = [dev newCommandQueue];
    if (q == nil) {
        return NO;
    }
    NSError *err = nil;
    NSString *src = [NSString stringWithUTF8String:kJonlibMetalShaderSource];
    MTLCompileOptions *opts = [[MTLCompileOptions alloc] init];
    id<MTLLibrary> lib = [dev newLibraryWithSource:src options:opts error:&err];
    if (lib == nil) {
        return NO;
    }
    id<MTLFunction> vs = [lib newFunctionWithName:@"jonlib_vs"];
    id<MTLFunction> fs = [lib newFunctionWithName:@"jonlib_fs"];
    if (vs == nil || fs == nil) {
        return NO;
    }

    MTLRenderPipelineDescriptor *desc = [[MTLRenderPipelineDescriptor alloc] init];
    desc.vertexFunction = vs;
    desc.fragmentFunction = fs;
    desc.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
    MTLRenderPipelineColorAttachmentDescriptor *att = desc.colorAttachments[0];
    att.pixelFormat = colorFormat;
    att.blendingEnabled = YES;
    // Straight-alpha src-over matching jonlib.Framebuffer.set_pixel.
    att.rgbBlendOperation = MTLBlendOperationAdd;
    att.sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
    att.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
    att.alphaBlendOperation = MTLBlendOperationAdd;
    att.sourceAlphaBlendFactor = MTLBlendFactorOne;
    att.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;

    id<MTLRenderPipelineState> pso = [dev newRenderPipelineStateWithDescriptor:desc error:&err];
    if (pso == nil) {
        return NO;
    }

    id<MTLFunction> vs3d = [lib newFunctionWithName:@"jonlib_vs_3d"];
    if (vs3d == nil) {
        return NO;
    }
    MTLRenderPipelineDescriptor *desc3d = [[MTLRenderPipelineDescriptor alloc] init];
    desc3d.vertexFunction = vs3d;
    desc3d.fragmentFunction = fs;
    desc3d.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
    MTLRenderPipelineColorAttachmentDescriptor *att3d = desc3d.colorAttachments[0];
    att3d.pixelFormat = colorFormat;
    att3d.blendingEnabled = YES;
    att3d.rgbBlendOperation = MTLBlendOperationAdd;
    att3d.sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
    att3d.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
    att3d.alphaBlendOperation = MTLBlendOperationAdd;
    att3d.sourceAlphaBlendFactor = MTLBlendFactorOne;
    att3d.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;

    id<MTLRenderPipelineState> pso3d = [dev newRenderPipelineStateWithDescriptor:desc3d error:&err];
    if (pso3d == nil) {
        return NO;
    }

    MTLDepthStencilDescriptor *ds2 = [[MTLDepthStencilDescriptor alloc] init];
    ds2.depthCompareFunction = MTLCompareFunctionAlways;
    ds2.depthWriteEnabled = NO;
    id<MTLDepthStencilState> dss2 = [dev newDepthStencilStateWithDescriptor:ds2];

    MTLDepthStencilDescriptor *ds3 = [[MTLDepthStencilDescriptor alloc] init];
    ds3.depthCompareFunction = MTLCompareFunctionLess;
    ds3.depthWriteEnabled = YES;
    id<MTLDepthStencilState> dss3 = [dev newDepthStencilStateWithDescriptor:ds3];
    if (dss2 == nil || dss3 == nil) {
        return NO;
    }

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
    ctx->pipeline = pso;
    ctx->pipeline3d = pso3d;
    ctx->depthState2d = dss2;
    ctx->depthState3d = dss3;
    ctx->whiteTex = wt;
    ctx->frameSem = dispatch_semaphore_create(JONLIB_RING_SLOTS);
    ctx->ringIndex = 0u;
    ctx->clearColor = MTLClearColorMake(0.0, 0.0, 0.0, 1.0);
    ctx->texCap = JONLIB_TEX_INIT_CAP;
    ctx->texSlots = calloc(ctx->texCap, sizeof(JonlibTexSlot));
    ctx->texFreeCap = JONLIB_TEX_INIT_CAP;
    ctx->texFree = calloc(ctx->texFreeCap, sizeof(uint32_t));
    ctx->stagedCmdCap = 256u;
    ctx->stagedCmds = calloc(ctx->stagedCmdCap, sizeof(JonlibDrawCmd));
    if (ctx->texSlots == NULL || ctx->texFree == NULL || ctx->stagedCmds == NULL) {
        return NO;
    }
    return YES;
}

static id<MTLTexture> lookup_texture(JonlibMacCtx *ctx, uint32_t slot, uint32_t gen) {
    if (gen == 0u || (size_t)slot >= ctx->texLen) {
        return ctx->whiteTex;
    }
    JonlibTexSlot *s = &ctx->texSlots[slot];
    if (!s->alive || s->gen != gen || s->tex == nil) {
        return ctx->whiteTex;
    }
    return s->tex;
}

static id<MTLTexture> active_target_texture(JonlibMacCtx *ctx) {
    if (ctx->offscreen) {
        return ctx->offscreenTex;
    }
    if (ctx->currentDrawable == nil && ctx->metalLayer != nil) {
        ctx->currentDrawable = [ctx->metalLayer nextDrawable];
    }
    return ctx->currentDrawable != nil ? ctx->currentDrawable.texture : nil;
}

static id<MTLTexture> ensure_depth_texture(JonlibMacCtx *ctx, id<MTLTexture> target) {
    if (target == nil) {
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

static void encode_empty_clear(JonlibMacCtx *ctx) {
    id<MTLTexture> target = active_target_texture(ctx);
    id<MTLTexture> depth = ensure_depth_texture(ctx, target);
    if (target == nil || depth == nil) {
        return;
    }
    if (ctx->currentCmdBuf == nil) {
        ctx->currentCmdBuf = [ctx->queue commandBuffer];
    }
    MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
    rp.colorAttachments[0].texture = target;
    rp.colorAttachments[0].loadAction = MTLLoadActionClear;
    rp.colorAttachments[0].storeAction = MTLStoreActionStore;
    rp.colorAttachments[0].clearColor = ctx->clearColor;
    rp.depthAttachment.texture = depth;
    rp.depthAttachment.loadAction = MTLLoadActionClear;
    rp.depthAttachment.storeAction = MTLStoreActionStore;
    rp.depthAttachment.clearDepth = 1.0;
    id<MTLRenderCommandEncoder> enc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:rp];
    [enc endEncoding];
    ctx->pendingClear = NO;
    ctx->pendingDepthClear = NO;
    ctx->hasSubmitted = YES;
}

uint64_t jonlib_mac_offscreen_create(uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u) {
        return 0u;
    }
    @autoreleasepool {
        JonlibMacCtx *ctx = [[JonlibMacCtx alloc] init];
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

uint64_t jonlib_mac_window_create(const char *title, uint32_t w, uint32_t h) {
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

        JonlibMacCtx *ctx = [[JonlibMacCtx alloc] init];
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
        NSString *nsTitle = (title != NULL) ? [NSString stringWithUTF8String:title] : @"jonlib";
        win.title = nsTitle != nil ? nsTitle : @"jonlib";
        win.acceptsMouseMovedEvents = YES;
        win.delegate = ctx;

        JonlibMetalView *view = [[JonlibMetalView alloc] initWithFrame:rect];
        view.wantsLayer = YES;
        view->ctx = ctx;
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

void jonlib_mac_destroy(uint64_t handle) {
    if (handle == 0u) {
        return;
    }
    @autoreleasepool {
        JonlibMacCtx *ctx = (__bridge_transfer JonlibMacCtx *)(void *)(uintptr_t)handle;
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
            ((JonlibMetalView *)ctx->metalView)->ctx = nil;
            ctx->metalView = nil;
        }
        ctx->metalLayer = nil;
        ctx->offscreenTex = nil;
        ctx->depthTex = nil;
        ctx->whiteTex = nil;
        for (int i = 0; i < JONLIB_RING_SLOTS; i++) {
            ctx->vbuf[i] = nil;
            ctx->vbufPtr[i] = NULL;
            ctx->ibuf[i] = nil;
            ctx->ibufPtr[i] = NULL;
            ctx->vbuf3d[i] = nil;
            ctx->ibuf3d[i] = nil;
        }
        ctx->depthState2d = nil;
        ctx->depthState3d = nil;
        ctx->pipeline = nil;
        ctx->pipeline3d = nil;
        ctx->queue = nil;
        ctx->device = nil;
    }
}

uint32_t jonlib_mac_width(uint64_t handle) {
    if (handle == 0u) return 0u;
    JonlibMacCtx *ctx = (__bridge JonlibMacCtx *)(void *)(uintptr_t)handle;
    return ctx->width;
}

uint32_t jonlib_mac_height(uint64_t handle) {
    if (handle == 0u) return 0u;
    JonlibMacCtx *ctx = (__bridge JonlibMacCtx *)(void *)(uintptr_t)handle;
    return ctx->height;
}

float jonlib_mac_scale(uint64_t handle) {
    if (handle == 0u) return 1.0f;
    JonlibMacCtx *ctx = (__bridge JonlibMacCtx *)(void *)(uintptr_t)handle;
    return ctx->scale;
}

uint64_t jonlib_mac_now_ns(void) {
    static mach_timebase_info_data_t info = {0, 0};
    if (info.denom == 0u) {
        mach_timebase_info(&info);
    }
    uint64_t ticks = mach_absolute_time();
    return (uint64_t)(((__uint128_t)ticks * info.numer) / info.denom);
}

uint32_t jonlib_mac_poll_events(uint64_t handle, JonlibMacEvent *out_events, size_t cap) {
    if (handle == 0u) {
        return 0u;
    }
    @autoreleasepool {
        JonlibMacCtx *ctx = (__bridge JonlibMacCtx *)(void *)(uintptr_t)handle;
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
            ctx->evHead = (ctx->evHead + 1u) % JONLIB_EV_CAP;
            ctx->evCount -= 1u;
            n += 1u;
        }
        return n;
    }
}

uint64_t jonlib_mac_tex_create(
    uint64_t handle,
    uint32_t w,
    uint32_t h,
    const uint8_t *rgba,
    size_t len
) {
    if (handle == 0u || w == 0u || h == 0u || rgba == NULL) {
        return 0u;
    }
    size_t needed = (size_t)w * (size_t)h * 4u;
    if (len < needed) {
        return 0u;
    }
    @autoreleasepool {
        JonlibMacCtx *ctx = (__bridge JonlibMacCtx *)(void *)(uintptr_t)handle;
        MTLTextureDescriptor *td =
            [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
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

        uint32_t slot = 0u;
        uint32_t gen = 1u;
        if (ctx->texFreeLen > 0u) {
            ctx->texFreeLen -= 1u;
            slot = ctx->texFree[ctx->texFreeLen];
            gen = ctx->texSlots[slot].gen;
            ctx->texSlots[slot].tex = tex;
            ctx->texSlots[slot].alive = 1u;
        } else {
            if (ctx->texLen >= ctx->texCap) {
                size_t newCap = ctx->texCap * 2u;
                JonlibTexSlot *next = calloc(newCap, sizeof(JonlibTexSlot));
                if (next == NULL) {
                    return 0u;
                }
                for (size_t i = 0; i < ctx->texCap; i++) {
                    next[i].tex = ctx->texSlots[i].tex;
                    next[i].gen = ctx->texSlots[i].gen;
                    next[i].alive = ctx->texSlots[i].alive;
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
        }
        return ((uint64_t)gen << 32) | (uint64_t)slot;
    }
}

int32_t jonlib_mac_tex_destroy(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) {
        return 0;
    }
    @autoreleasepool {
        JonlibMacCtx *ctx = (__bridge JonlibMacCtx *)(void *)(uintptr_t)handle;
        if ((size_t)slot >= ctx->texLen) {
            return 0;
        }
        JonlibTexSlot *s = &ctx->texSlots[slot];
        if (!s->alive || s->gen != gen) {
            return 0;
        }
        s->tex = nil;
        s->alive = 0u;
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

int32_t jonlib_mac_tex_valid(uint64_t handle, uint32_t slot, uint32_t gen) {
    if (handle == 0u || gen == 0u) {
        return 0;
    }
    JonlibMacCtx *ctx = (__bridge JonlibMacCtx *)(void *)(uintptr_t)handle;
    if ((size_t)slot >= ctx->texLen) {
        return 0;
    }
    JonlibTexSlot *s = &ctx->texSlots[slot];
    return (s->alive && s->gen == gen) ? 1 : 0;
}

int32_t jonlib_mac_begin_frame(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (handle == 0u) {
        return 0;
    }
    @autoreleasepool {
        JonlibMacCtx *ctx = (__bridge JonlibMacCtx *)(void *)(uintptr_t)handle;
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
        ctx->ringIndex = (ctx->ringIndex + 1u) % JONLIB_RING_SLOTS;
        uint32_t slot = ctx->ringIndex;
        ctx->vbufOff[slot] = 0u;
        ctx->ibufOff[slot] = 0u;
        ctx->vbuf3dOff[slot] = 0u;
        ctx->ibuf3dOff[slot] = 0u;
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
    JonlibMacCtx *ctx
) {
    @autoreleasepool {
        // Wait for prior GPU work using this slot before reallocating a larger buffer.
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
    JonlibMacCtx *ctx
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

static inline JonlibVertex2D apply_cam2d(const JonlibMacCtx *ctx, JonlibVertex2D v) {
    float dx = (v.px - ctx->cam2dTargetX) * ctx->cam2dZoom;
    float dy = (v.py - ctx->cam2dTargetY) * ctx->cam2dZoom;
    v.px = dx * ctx->cam2dCos - dy * ctx->cam2dSin + ctx->cam2dOffsetX;
    v.py = dx * ctx->cam2dSin + dy * ctx->cam2dCos + ctx->cam2dOffsetY;
    return v;
}

static inline BOOL append_staged_cmd(
    JonlibMacCtx *ctx,
    uint32_t tex_slot,
    uint32_t tex_gen,
    uint32_t added_indices
) {
    if (added_indices == 0u) {
        return YES;
    }
    if (ctx->stagedCmdLen > 0u) {
        JonlibDrawCmd *last = &ctx->stagedCmds[ctx->stagedCmdLen - 1u];
        if (last->tex_slot == tex_slot && last->tex_gen == tex_gen) {
            last->index_count += added_indices;
            return YES;
        }
    }
    if (ctx->stagedCmdLen >= ctx->stagedCmdCap) {
        size_t newCap = (ctx->stagedCmdCap == 0u) ? 256u : ctx->stagedCmdCap * 2u;
        JonlibDrawCmd *next = realloc(ctx->stagedCmds, newCap * sizeof(JonlibDrawCmd));
        if (next == NULL) {
            return NO;
        }
        ctx->stagedCmds = next;
        ctx->stagedCmdCap = newCap;
    }
    JonlibDrawCmd cmd = {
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
    JonlibMacCtx *ctx,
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

void jonlib_mac_set_camera_2d(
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
    JonlibMacCtx *ctx = (__bridge JonlibMacCtx *)(void *)(uintptr_t)handle;
    ctx->cam2dActive = YES;
    ctx->cam2dTargetX = target_x;
    ctx->cam2dTargetY = target_y;
    ctx->cam2dOffsetX = offset_x;
    ctx->cam2dOffsetY = offset_y;
    ctx->cam2dZoom = zoom;
    ctx->cam2dSin = rot_sin;
    ctx->cam2dCos = rot_cos;
}

void jonlib_mac_clear_camera_2d(uint64_t handle) {
    if (handle == 0u) return;
    JonlibMacCtx *ctx = (__bridge JonlibMacCtx *)(void *)(uintptr_t)handle;
    ctx->cam2dActive = NO;
}

void jonlib_mac_clear_2d(uint64_t handle) {
    if (handle == 0u) return;
    JonlibMacCtx *ctx = (__bridge JonlibMacCtx *)(void *)(uintptr_t)handle;
    uint32_t slot = ctx->ringIndex;
    ctx->vbufOff[slot] = ctx->stagedVStart;
    ctx->ibufOff[slot] = ctx->stagedIStart;
    ctx->stagedVertCount = 0u;
    ctx->stagedIndexCount = 0u;
    ctx->stagedCmdLen = 0u;
    ctx->cam2dActive = NO;
}

int32_t jonlib_mac_push_triangle_2d(
    uint64_t handle,
    const JonlibVertex2D *v0,
    const JonlibVertex2D *v1,
    const JonlibVertex2D *v2,
    uint32_t tex_slot,
    uint32_t tex_gen
) {
    if (handle == 0u || v0 == NULL || v1 == NULL || v2 == NULL) {
        return 0;
    }
    JonlibMacCtx *ctx = (__bridge JonlibMacCtx *)(void *)(uintptr_t)handle;
    if (UINT32_MAX - ctx->stagedVertCount < 3u || UINT32_MAX - ctx->stagedIndexCount < 3u) {
        return 0;
    }
    uint32_t slot = ctx->ringIndex;
    const size_t vbytes = 3u * sizeof(JonlibVertex2D);
    const size_t ibytes = 3u * sizeof(uint32_t);
    if (!ensure_staged_2d_space(ctx, slot, vbytes, ibytes)) {
        return 0;
    }
    JonlibVertex2D *dstV = (JonlibVertex2D *)(ctx->vbufPtr[slot] + ctx->vbufOff[slot]);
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

int32_t jonlib_mac_push_quad_2d(
    uint64_t handle,
    const JonlibVertex2D *v0,
    const JonlibVertex2D *v1,
    const JonlibVertex2D *v2,
    const JonlibVertex2D *v3,
    uint32_t tex_slot,
    uint32_t tex_gen
) {
    if (handle == 0u || v0 == NULL || v1 == NULL || v2 == NULL || v3 == NULL) {
        return 0;
    }
    JonlibMacCtx *ctx = (__bridge JonlibMacCtx *)(void *)(uintptr_t)handle;
    if (UINT32_MAX - ctx->stagedVertCount < 4u || UINT32_MAX - ctx->stagedIndexCount < 6u) {
        return 0;
    }
    uint32_t slot = ctx->ringIndex;
    const size_t vbytes = 4u * sizeof(JonlibVertex2D);
    const size_t ibytes = 6u * sizeof(uint32_t);
    if (!ensure_staged_2d_space(ctx, slot, vbytes, ibytes)) {
        return 0;
    }
    JonlibVertex2D *dstV = (JonlibVertex2D *)(ctx->vbufPtr[slot] + ctx->vbufOff[slot]);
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

int32_t jonlib_mac_push_mesh_2d(
    uint64_t handle,
    const JonlibVertex2D *verts,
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
    JonlibMacCtx *ctx = (__bridge JonlibMacCtx *)(void *)(uintptr_t)handle;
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
    size_t vbytes = vert_count * sizeof(JonlibVertex2D);
    size_t ibytes = index_count * sizeof(uint32_t);
    if (!ensure_staged_2d_space(ctx, slot, vbytes, ibytes)) {
        return 0;
    }
    JonlibVertex2D *dstV = (JonlibVertex2D *)(ctx->vbufPtr[slot] + ctx->vbufOff[slot]);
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

int32_t jonlib_mac_flush_2d(uint64_t handle) {
    if (handle == 0u) {
        return 0;
    }
    JonlibMacCtx *ctx = (__bridge JonlibMacCtx *)(void *)(uintptr_t)handle;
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
        if (ctx->currentCmdBuf == nil) {
            ctx->currentCmdBuf = [ctx->queue commandBuffer];
        }
        MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
        rp.colorAttachments[0].texture = target;
        rp.colorAttachments[0].loadAction = ctx->pendingClear ? MTLLoadActionClear : MTLLoadActionLoad;
        rp.colorAttachments[0].storeAction = MTLStoreActionStore;
        rp.colorAttachments[0].clearColor = ctx->clearColor;
        rp.depthAttachment.texture = depth;
        rp.depthAttachment.loadAction = ctx->pendingDepthClear ? MTLLoadActionClear : MTLLoadActionLoad;
        rp.depthAttachment.storeAction = MTLStoreActionStore;
        rp.depthAttachment.clearDepth = 1.0;

        id<MTLRenderCommandEncoder> enc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:rp];
        [enc setRenderPipelineState:ctx->pipeline];
        [enc setDepthStencilState:ctx->depthState2d];
        [enc setCullMode:MTLCullModeNone];
        [enc setVertexBuffer:ctx->vbuf[slot] offset:ctx->stagedVStart atIndex:0];
        JonlibUniforms u = {
            .viewport_w = (float)(ctx->width > 0u ? ctx->width : 1u),
            .viewport_h = (float)(ctx->height > 0u ? ctx->height : 1u),
            .pad0 = 0.0f,
            .pad1 = 0.0f,
        };
        [enc setVertexBytes:&u length:sizeof(u) atIndex:1];

        for (size_t i = 0u; i < ctx->stagedCmdLen; i++) {
            JonlibDrawCmd cmd = ctx->stagedCmds[i];
            if (cmd.index_count == 0u) {
                continue;
            }
            if ((size_t)cmd.first_index > (size_t)ctx->stagedIndexCount ||
                (size_t)cmd.index_count > (size_t)ctx->stagedIndexCount - (size_t)cmd.first_index) {
                continue;
            }
            id<MTLTexture> tex = lookup_texture(ctx, cmd.tex_slot, cmd.tex_gen);
            [enc setFragmentTexture:tex atIndex:0];
            [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                            indexCount:cmd.index_count
                             indexType:MTLIndexTypeUInt32
                           indexBuffer:ctx->ibuf[slot]
                     indexBufferOffset:ctx->stagedIStart + (size_t)cmd.first_index * sizeof(uint32_t)];
        }
        [enc endEncoding];
        ctx->stagedVertCount = 0u;
        ctx->stagedIndexCount = 0u;
        ctx->stagedCmdLen = 0u;
        ctx->pendingClear = NO;
        ctx->pendingDepthClear = NO;
        ctx->hasSubmitted = YES;
        return 1;
    }
}

int32_t jonlib_mac_submit_batch(
    uint64_t handle,
    const JonlibVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibDrawCmd *cmds,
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
        JonlibMacCtx *ctx = (__bridge JonlibMacCtx *)(void *)(uintptr_t)handle;
        id<MTLTexture> target = active_target_texture(ctx);
        id<MTLTexture> depth = ensure_depth_texture(ctx, target);
        if (target == nil || depth == nil) {
            return 0;
        }
        uint32_t slot = ctx->ringIndex;
        size_t vbytes = vert_count * sizeof(JonlibVertex2D);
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

        if (ctx->currentCmdBuf == nil) {
            ctx->currentCmdBuf = [ctx->queue commandBuffer];
        }
        MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
        rp.colorAttachments[0].texture = target;
        rp.colorAttachments[0].loadAction = ctx->pendingClear ? MTLLoadActionClear : MTLLoadActionLoad;
        rp.colorAttachments[0].storeAction = MTLStoreActionStore;
        rp.colorAttachments[0].clearColor = ctx->clearColor;
        rp.depthAttachment.texture = depth;
        rp.depthAttachment.loadAction = ctx->pendingDepthClear ? MTLLoadActionClear : MTLLoadActionLoad;
        rp.depthAttachment.storeAction = MTLStoreActionStore;
        rp.depthAttachment.clearDepth = 1.0;

        id<MTLRenderCommandEncoder> enc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:rp];
        [enc setRenderPipelineState:ctx->pipeline];
        [enc setDepthStencilState:ctx->depthState2d];
        [enc setCullMode:MTLCullModeNone];
        [enc setVertexBuffer:ctx->vbuf[slot] offset:voff atIndex:0];
        JonlibUniforms u = {
            .viewport_w = (float)(ctx->width > 0u ? ctx->width : 1u),
            .viewport_h = (float)(ctx->height > 0u ? ctx->height : 1u),
            .pad0 = 0.0f,
            .pad1 = 0.0f,
        };
        [enc setVertexBytes:&u length:sizeof(u) atIndex:1];

        for (size_t i = 0; i < cmd_count; i++) {
            JonlibDrawCmd cmd = cmds[i];
            if (cmd.index_count == 0u) {
                continue;
            }
            if ((size_t)cmd.first_index > index_count ||
                (size_t)cmd.index_count > index_count - (size_t)cmd.first_index) {
                continue;
            }
            id<MTLTexture> tex = lookup_texture(ctx, cmd.tex_slot, cmd.tex_gen);
            [enc setFragmentTexture:tex atIndex:0];
            [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                            indexCount:cmd.index_count
                             indexType:MTLIndexTypeUInt32
                           indexBuffer:ctx->ibuf[slot]
                     indexBufferOffset:ioff + (size_t)cmd.first_index * sizeof(uint32_t)];
        }
        [enc endEncoding];
        ctx->pendingClear = NO;
        ctx->pendingDepthClear = NO;
        ctx->hasSubmitted = YES;
        return 1;
    }
}

int32_t jonlib_mac_submit_batch_3d(
    uint64_t handle,
    const JonlibVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibDrawCmd *cmds,
    size_t cmd_count,
    const JonlibUniforms3D *uniforms
) {
    if (handle == 0u) {
        return 0;
    }
    (void)jonlib_mac_flush_2d(handle);
    if (vert_count == 0u || index_count == 0u || cmd_count == 0u) {
        return 1;
    }
    if (verts == NULL || indices == NULL || cmds == NULL || uniforms == NULL) {
        return 0;
    }
    @autoreleasepool {
        JonlibMacCtx *ctx = (__bridge JonlibMacCtx *)(void *)(uintptr_t)handle;
        id<MTLTexture> target = active_target_texture(ctx);
        id<MTLTexture> depth = ensure_depth_texture(ctx, target);
        if (target == nil || depth == nil) {
            return 0;
        }
        uint32_t slot = ctx->ringIndex;
        size_t vbytes = vert_count * sizeof(JonlibVertex3D);
        size_t ibytes = index_count * sizeof(uint32_t);
        size_t voff = 0u;
        size_t ioff = 0u;
        if (!ensure_ring_space(ctx->device, &ctx->vbuf3d[slot], NULL, &ctx->vbuf3dCap[slot], &ctx->vbuf3dOff[slot], vbytes, &voff, ctx)) {
            return 0;
        }
        if (!ensure_ring_space(ctx->device, &ctx->ibuf3d[slot], NULL, &ctx->ibuf3dCap[slot], &ctx->ibuf3dOff[slot], ibytes, &ioff, ctx)) {
            return 0;
        }
        memcpy((uint8_t *)ctx->vbuf3d[slot].contents + voff, verts, vbytes);
        memcpy((uint8_t *)ctx->ibuf3d[slot].contents + ioff, indices, ibytes);

        if (ctx->currentCmdBuf == nil) {
            ctx->currentCmdBuf = [ctx->queue commandBuffer];
        }
        MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
        rp.colorAttachments[0].texture = target;
        rp.colorAttachments[0].loadAction = ctx->pendingClear ? MTLLoadActionClear : MTLLoadActionLoad;
        rp.colorAttachments[0].storeAction = MTLStoreActionStore;
        rp.colorAttachments[0].clearColor = ctx->clearColor;
        rp.depthAttachment.texture = depth;
        rp.depthAttachment.loadAction = ctx->pendingDepthClear ? MTLLoadActionClear : MTLLoadActionLoad;
        rp.depthAttachment.storeAction = MTLStoreActionStore;
        rp.depthAttachment.clearDepth = 1.0;

        id<MTLRenderCommandEncoder> enc = [ctx->currentCmdBuf renderCommandEncoderWithDescriptor:rp];
        [enc setRenderPipelineState:ctx->pipeline3d];
        [enc setDepthStencilState:ctx->depthState3d];
        [enc setCullMode:MTLCullModeNone];
        [enc setVertexBuffer:ctx->vbuf3d[slot] offset:voff atIndex:0];
        [enc setVertexBytes:uniforms length:sizeof(JonlibUniforms3D) atIndex:1];

        for (size_t i = 0; i < cmd_count; i++) {
            JonlibDrawCmd cmd = cmds[i];
            if (cmd.index_count == 0u) {
                continue;
            }
            if ((size_t)cmd.first_index > index_count ||
                (size_t)cmd.index_count > index_count - (size_t)cmd.first_index) {
                continue;
            }
            id<MTLTexture> tex = lookup_texture(ctx, cmd.tex_slot, cmd.tex_gen);
            [enc setFragmentTexture:tex atIndex:0];
            [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle
                            indexCount:cmd.index_count
                             indexType:MTLIndexTypeUInt32
                           indexBuffer:ctx->ibuf3d[slot]
                     indexBufferOffset:ioff + (size_t)cmd.first_index * sizeof(uint32_t)];
        }
        [enc endEncoding];
        ctx->pendingClear = NO;
        ctx->pendingDepthClear = NO;
        ctx->hasSubmitted = YES;
        return 1;
    }
}

int32_t jonlib_mac_end_frame(uint64_t handle) {
    if (handle == 0u) {
        return 0;
    }
    (void)jonlib_mac_flush_2d(handle);
    @autoreleasepool {
        JonlibMacCtx *ctx = (__bridge JonlibMacCtx *)(void *)(uintptr_t)handle;
        if (ctx->pendingClear || !ctx->hasSubmitted) {
            encode_empty_clear(ctx);
        }
        if (ctx->currentCmdBuf != nil) {
            id<MTLCommandBuffer> cb = ctx->currentCmdBuf;
            ctx->currentCmdBuf = nil;
            if (!ctx->offscreen && ctx->currentDrawable != nil) {
                [cb presentDrawable:ctx->currentDrawable];
            }
            if (ctx->offscreen) {
                [cb commit];
                [cb waitUntilCompleted];
                ctx->lastSubmittedCmdBuf = nil;
            } else {
                dispatch_semaphore_t sem = ctx->frameSem;
                [cb addCompletedHandler:^(id<MTLCommandBuffer> _Nonnull completed) {
                    (void)completed;
                    dispatch_semaphore_signal(sem);
                }];
                ctx->semAcquired = NO;
                [cb commit];
                ctx->lastSubmittedCmdBuf = cb;
            }
        } else if (!ctx->offscreen && ctx->semAcquired && ctx->frameSem != nil) {
            dispatch_semaphore_signal(ctx->frameSem);
            ctx->semAcquired = NO;
        }
        ctx->currentDrawable = nil;
        ctx->frameOpen = NO;
        ctx->pendingClear = NO;
        ctx->pendingDepthClear = NO;
        ctx->hasSubmitted = NO;
        return 1;
    }
}

int32_t jonlib_mac_offscreen_readback(uint64_t handle, uint8_t *out_rgba, size_t out_len) {
    if (handle == 0u || out_rgba == NULL) {
        return 0;
    }
    @autoreleasepool {
        JonlibMacCtx *ctx = (__bridge JonlibMacCtx *)(void *)(uintptr_t)handle;
        if (!ctx->offscreen || ctx->offscreenTex == nil) {
            return 0;
        }
        size_t rowBytes = (size_t)ctx->width * 4u;
        size_t needed = rowBytes * (size_t)ctx->height;
        if (out_len < needed) {
            return 0;
        }
        if (ctx->pendingClear || ctx->currentCmdBuf != nil) {
            jonlib_mac_end_frame(handle);
        }
        [ctx->offscreenTex getBytes:out_rgba
                        bytesPerRow:rowBytes
                         fromRegion:MTLRegionMake2D(0, 0, ctx->width, ctx->height)
                        mipmapLevel:0];
        return 1;
    }
}

#define JONLIB_AUDIO_BUF_COUNT 3
#define JONLIB_AUDIO_BUF_FRAMES 1024u

typedef struct JonlibAudioCtx {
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
    AudioQueueBufferRef bufs[JONLIB_AUDIO_BUF_COUNT];
} JonlibAudioCtx;

static uint32_t jonlib_audio_pull_locked(JonlibAudioCtx *ac, float *dst, uint32_t frames) {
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

static void jonlib_audio_queue_cb(
    void *in_user_data,
    AudioQueueRef in_aq,
    AudioQueueBufferRef in_buf
) {
    JonlibAudioCtx *ac = (JonlibAudioCtx *)in_user_data;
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
    (void)jonlib_audio_pull_locked(ac, out, JONLIB_AUDIO_BUF_FRAMES);
    in_buf->mAudioDataByteSize = JONLIB_AUDIO_BUF_FRAMES * 2u * (uint32_t)sizeof(float);
    AudioQueueEnqueueBuffer(in_aq, in_buf, 0u, NULL);
}

uint64_t jonlib_mac_audio_create(uint32_t sample_rate, int32_t headless_null) {
    uint32_t sr = (sample_rate == 0u) ? 48000u : sample_rate;
    JonlibAudioCtx *ac = calloc(1u, sizeof(JonlibAudioCtx));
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
        OSStatus st = AudioQueueNewOutput(&fmt, jonlib_audio_queue_cb, ac, NULL, NULL, 0u, &aq);
        if (st == noErr && aq != NULL) {
            ac->queue = aq;
            BOOL ok = YES;
            UInt32 bufBytes = JONLIB_AUDIO_BUF_FRAMES * 2u * (UInt32)sizeof(float);
            for (int i = 0; i < JONLIB_AUDIO_BUF_COUNT; i++) {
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

void jonlib_mac_audio_destroy(uint64_t handle) {
    if (handle == 0u) {
        return;
    }
    JonlibAudioCtx *ac = (JonlibAudioCtx *)(uintptr_t)handle;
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

int32_t jonlib_mac_audio_is_live(uint64_t handle) {
    if (handle == 0u) {
        return 0;
    }
    JonlibAudioCtx *ac = (JonlibAudioCtx *)(uintptr_t)handle;
    return ac->queue_live;
}

uint32_t jonlib_mac_audio_push(uint64_t handle, const float *pcm, size_t sample_count) {
    if (handle == 0u || pcm == NULL || sample_count < 2u) {
        return 0u;
    }
    JonlibAudioCtx *ac = (JonlibAudioCtx *)(uintptr_t)handle;
    uint32_t req_frames = (uint32_t)(sample_count / 2u);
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

uint32_t jonlib_mac_audio_pull_test(uint64_t handle, float *out_pcm, size_t sample_count) {
    if (handle == 0u || out_pcm == NULL || sample_count < 2u) {
        return 0u;
    }
    JonlibAudioCtx *ac = (JonlibAudioCtx *)(uintptr_t)handle;
    uint32_t req_frames = (uint32_t)(sample_count / 2u);
    return jonlib_audio_pull_locked(ac, out_pcm, req_frames);
}

uint32_t jonlib_mac_audio_queued_frames(uint64_t handle) {
    if (handle == 0u) {
        return 0u;
    }
    JonlibAudioCtx *ac = (JonlibAudioCtx *)(uintptr_t)handle;
    os_unfair_lock_lock(&ac->lock);
    uint32_t q = ac->count_frames;
    os_unfair_lock_unlock(&ac->lock);
    return q;
}
