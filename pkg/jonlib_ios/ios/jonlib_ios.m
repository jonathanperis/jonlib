// iOS native backend shim foundation: UIKit + CAMetalLayer + CADisplayLink + UITouch + GCController + AudioQueue.
#include "jonlib_ios.h"

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if defined(__APPLE__) && TARGET_OS_IPHONE

#import <AudioToolbox/AudioToolbox.h>
#import <Foundation/Foundation.h>
#import <GameController/GameController.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#import <QuartzCore/CADisplayLink.h>
#import <UIKit/UIKit.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define JONLIB_IOS_EV_CAP 512u
#define JONLIB_IOS_EV_RESIZE 7u
#define JONLIB_IOS_EV_CLOSE 8u
#define JONLIB_IOS_EV_TOUCH_DOWN 10u
#define JONLIB_IOS_EV_TOUCH_UP 11u
#define JONLIB_IOS_EV_TOUCH_MOVE 12u
#define JONLIB_IOS_EV_TOUCH_CANCEL 13u

typedef struct JonlibIosCtx {
    uint32_t width;
    uint32_t height;
    float scale;
    uint8_t clear_rgba[4];
    JonlibIosEvent events[JONLIB_IOS_EV_CAP];
    uint32_t ev_head;
    uint32_t ev_tail;
    uint32_t ev_count;
    id<MTLDevice> device;
    id<MTLCommandQueue> queue;
    id<MTLCommandBuffer> cmd_buf;
    CAMetalLayer *metal_layer;
    id<CAMetalDrawable> drawable;
    UIView *view;
    CADisplayLink *display_link;
} JonlibIosCtx;

typedef struct JonlibIosAudio {
    AudioQueueRef queue;
    float *ring;
    uint32_t cap_frames;
    uint32_t read_pos;
    uint32_t write_pos;
    uint32_t count_frames;
    uint32_t sample_rate;
} JonlibIosAudio;

static void ios_push_event(JonlibIosCtx *c, uint32_t kind, uint32_t code, float a, float b) {
    if (c == NULL || c->ev_count >= JONLIB_IOS_EV_CAP) return;
    JonlibIosEvent ev = { kind, code, a, b };
    c->events[c->ev_tail] = ev;
    c->ev_tail = (c->ev_tail + 1u) % JONLIB_IOS_EV_CAP;
    c->ev_count += 1u;
}

@interface JonlibMetalView : UIView
@property (nonatomic, assign) JonlibIosCtx *ctx;
@property (nonatomic, strong) NSMutableArray *touchSlots;
@end

@implementation JonlibMetalView

+ (Class)layerClass {
    return [CAMetalLayer class];
}

- (instancetype)initWithFrame:(CGRect)frame ctx:(JonlibIosCtx *)ctx {
    self = [super initWithFrame:frame];
    if (self != nil) {
        _ctx = ctx;
        _touchSlots = [NSMutableArray arrayWithCapacity:10u];
        for (NSUInteger i = 0u; i < 10u; i++) {
            [_touchSlots addObject:[NSNull null]];
        }
        self.multipleTouchEnabled = YES;
        CAMetalLayer *ml = (CAMetalLayer *)self.layer;
        ml.pixelFormat = MTLPixelFormatBGRA8Unorm;
        ml.framebufferOnly = YES;
        if (ctx != NULL) {
            ml.device = ctx->device;
            ctx->metal_layer = ml;
        }
    }
    return self;
}

- (void)layoutSubviews {
    [super layoutSubviews];
    if (_ctx == NULL || _ctx->metal_layer == NULL) return;
    CGFloat sc = self.window.screen.scale > 0.0 ? self.window.screen.scale : 1.0;
    uint32_t nw = (uint32_t)(self.bounds.size.width * sc);
    uint32_t nh = (uint32_t)(self.bounds.size.height * sc);
    if (nw > 0u && nh > 0u && (nw != _ctx->width || nh != _ctx->height)) {
        _ctx->width = nw;
        _ctx->height = nh;
        _ctx->scale = (float)sc;
        _ctx->metal_layer.contentsScale = sc;
        _ctx->metal_layer.drawableSize = CGSizeMake(nw, nh);
        ios_push_event(_ctx, JONLIB_IOS_EV_RESIZE, 0u, (float)nw, (float)nh);
    }
}

- (uint32_t)slotForTouch:(UITouch *)t assignIfMissing:(BOOL)assign remove:(BOOL)remove {
    NSUInteger idx = [_touchSlots indexOfObjectIdenticalTo:t];
    if (idx == NSNotFound && assign) {
        for (NSUInteger i = 0u; i < _touchSlots.count; i++) {
            if (_touchSlots[i] == [NSNull null]) {
                _touchSlots[i] = t;
                idx = i;
                break;
            }
        }
    }
    if (idx == NSNotFound) return 0u;
    if (remove) {
        _touchSlots[idx] = [NSNull null];
    }
    return (uint32_t)(idx + 1u);
}

- (void)pushTouches:(NSSet<UITouch *> *)touches kind:(uint32_t)kind {
    if (_ctx == NULL) return;
    CGFloat sc = _ctx->scale > 0.0f ? (CGFloat)_ctx->scale : 1.0;
    BOOL assign = (kind == JONLIB_IOS_EV_TOUCH_DOWN || kind == JONLIB_IOS_EV_TOUCH_MOVE);
    BOOL remove = (kind == JONLIB_IOS_EV_TOUCH_UP);
    for (UITouch *t in touches) {
        CGPoint p = [t locationInView:self];
        uint32_t tid = [self slotForTouch:t assignIfMissing:assign remove:remove];
        if (tid != 0u) {
            ios_push_event(_ctx, kind, tid, (float)(p.x * sc), (float)(p.y * sc));
        }
    }
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    (void)event;
    [self pushTouches:touches kind:JONLIB_IOS_EV_TOUCH_DOWN];
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    (void)event;
    [self pushTouches:touches kind:JONLIB_IOS_EV_TOUCH_MOVE];
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    (void)event;
    [self pushTouches:touches kind:JONLIB_IOS_EV_TOUCH_UP];
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    (void)event;
    (void)touches;
    for (NSUInteger i = 0u; i < _touchSlots.count; i++) {
        _touchSlots[i] = [NSNull null];
    }
    ios_push_event(_ctx, JONLIB_IOS_EV_TOUCH_CANCEL, 0u, 0.0f, 0.0f);
}

@end

static void ios_aq_callback(void *user_data, AudioQueueRef q, AudioQueueBufferRef buf) {
    JonlibIosAudio *a = (JonlibIosAudio *)user_data;
    if (a == NULL || buf == NULL || buf->mAudioData == NULL) return;
    uint32_t req_frames = buf->mAudioDataBytesCapacity / (2u * sizeof(float));
    float *dst = (float *)buf->mAudioData;
    uint32_t take = req_frames < a->count_frames ? req_frames : a->count_frames;
    for (uint32_t i = 0u; i < take; i++) {
        uint32_t si = a->read_pos * 2u;
        dst[i * 2u] = a->ring[si];
        dst[i * 2u + 1u] = a->ring[si + 1u];
        a->read_pos = (a->read_pos + 1u) % a->cap_frames;
    }
    a->count_frames -= take;
    for (uint32_t i = take; i < req_frames; i++) {
        dst[i * 2u] = 0.0f;
        dst[i * 2u + 1u] = 0.0f;
    }
    buf->mAudioDataByteSize = req_frames * 2u * sizeof(float);
    (void)AudioQueueEnqueueBuffer(q, buf, 0u, NULL);
}

uint64_t jonlib_ios_app_create(uint32_t w, uint32_t h) {
    JonlibIosCtx *c = (JonlibIosCtx *)calloc(1u, sizeof(JonlibIosCtx));
    if (c == NULL) return 0u;
    c->width = w == 0u ? 1u : w;
    c->height = h == 0u ? 1u : h;
    c->scale = 1.0f;
    c->clear_rgba[3] = 255u;
    c->device = MTLCreateSystemDefaultDevice();
    if (c->device != nil) {
        c->queue = [c->device newCommandQueue];
    }
    c->view = [[JonlibMetalView alloc] initWithFrame:CGRectMake(0.0, 0.0, (CGFloat)c->width, (CGFloat)c->height) ctx:c];
    return (uint64_t)(uintptr_t)c;
}

void jonlib_ios_app_destroy(uint64_t handle) {
    if (handle == 0u) return;
    JonlibIosCtx *c = (JonlibIosCtx *)(uintptr_t)handle;
    if (c->display_link != nil) {
        [c->display_link invalidate];
        c->display_link = nil;
    }
    c->drawable = nil;
    c->cmd_buf = nil;
    c->metal_layer = nil;
    c->view = nil;
    c->queue = nil;
    c->device = nil;
    free(c);
}

uint32_t jonlib_ios_width(uint64_t handle) { return handle ? ((JonlibIosCtx *)(uintptr_t)handle)->width : 0u; }
uint32_t jonlib_ios_height(uint64_t handle) { return handle ? ((JonlibIosCtx *)(uintptr_t)handle)->height : 0u; }
float jonlib_ios_scale(uint64_t handle) { return handle ? ((JonlibIosCtx *)(uintptr_t)handle)->scale : 1.0f; }

uint64_t jonlib_ios_now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0u;
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

uint32_t jonlib_ios_poll_events(uint64_t handle, JonlibIosEvent *out_events, size_t cap) {
    if (handle == 0u || out_events == NULL || cap == 0u) return 0u;
    JonlibIosCtx *c = (JonlibIosCtx *)(uintptr_t)handle;
    uint32_t n = 0u;
    while (c->ev_count > 0u && (size_t)n < cap) {
        out_events[n++] = c->events[c->ev_head];
        c->ev_head = (c->ev_head + 1u) % JONLIB_IOS_EV_CAP;
        c->ev_count -= 1u;
    }
    return n;
}

uint32_t jonlib_ios_poll_gamepads(JonlibIosGamepad *out_pads, size_t cap) {
    if (out_pads == NULL || cap == 0u) return 0u;
    size_t max_p = cap < 4u ? cap : 4u;
    memset(out_pads, 0, max_p * sizeof(JonlibIosGamepad));
    uint32_t count = 0u;
    for (GCController *gc in [GCController controllers]) {
        if ((size_t)count >= max_p) break;
        GCExtendedGamepad *gp = gc.extendedGamepad;
        if (gp == nil) continue;
        JonlibIosGamepad *dst = &out_pads[count];
        dst->connected = 1u;
        const char *vn = gc.vendorName != nil ? gc.vendorName.UTF8String : "GCController";
        if (vn != NULL) {
            size_t len = strlen(vn);
            if (len > 63u) len = 63u;
            memcpy(dst->name, vn, len);
        }
        dst->buttons[0] = gp.buttonA.isPressed ? 1u : 0u;
        dst->buttons[1] = gp.buttonB.isPressed ? 1u : 0u;
        dst->buttons[2] = gp.buttonX.isPressed ? 1u : 0u;
        dst->buttons[3] = gp.buttonY.isPressed ? 1u : 0u;
        dst->buttons[4] = gp.leftShoulder.isPressed ? 1u : 0u;
        dst->buttons[5] = gp.rightShoulder.isPressed ? 1u : 0u;
        dst->buttons[7] = gp.buttonMenu.isPressed ? 1u : 0u;
        dst->buttons[11] = gp.dpad.up.isPressed ? 1u : 0u;
        dst->buttons[12] = gp.dpad.right.isPressed ? 1u : 0u;
        dst->buttons[13] = gp.dpad.down.isPressed ? 1u : 0u;
        dst->buttons[14] = gp.dpad.left.isPressed ? 1u : 0u;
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

int32_t jonlib_ios_begin_frame(uint64_t handle, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (handle == 0u) return 0;
    JonlibIosCtx *c = (JonlibIosCtx *)(uintptr_t)handle;
    c->clear_rgba[0] = r; c->clear_rgba[1] = g; c->clear_rgba[2] = b; c->clear_rgba[3] = a;
    if (c->queue == nil || c->metal_layer == nil) return 0;
    c->drawable = [c->metal_layer nextDrawable];
    if (c->drawable == nil) return 0;
    c->cmd_buf = [c->queue commandBuffer];
    return c->cmd_buf != nil ? 1 : 0;
}

int32_t jonlib_ios_submit_batch(
    uint64_t handle,
    const JonlibIosVertex2D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibIosDrawCmd *cmds,
    size_t cmd_count
) {
    (void)handle; (void)verts; (void)vert_count; (void)indices; (void)index_count; (void)cmds; (void)cmd_count;
    return handle != 0u ? 1 : 0;
}

int32_t jonlib_ios_submit_batch_3d(
    uint64_t handle,
    const JonlibIosVertex3D *verts,
    size_t vert_count,
    const uint32_t *indices,
    size_t index_count,
    const JonlibIosDrawCmd *cmds,
    size_t cmd_count,
    const JonlibIosUniforms3D *uniforms
) {
    (void)handle; (void)verts; (void)vert_count; (void)indices; (void)index_count; (void)cmds; (void)cmd_count; (void)uniforms;
    return handle != 0u ? 1 : 0;
}

int32_t jonlib_ios_end_frame(uint64_t handle) {
    if (handle == 0u) return 0;
    JonlibIosCtx *c = (JonlibIosCtx *)(uintptr_t)handle;
    if (c->cmd_buf != nil && c->drawable != nil) {
        [c->cmd_buf presentDrawable:c->drawable];
        [c->cmd_buf commit];
    }
    c->drawable = nil;
    c->cmd_buf = nil;
    return 1;
}

uint64_t jonlib_ios_audio_create(uint32_t sample_rate) {
    uint32_t sr = sample_rate == 0u ? 48000u : sample_rate;
    JonlibIosAudio *a = (JonlibIosAudio *)calloc(1u, sizeof(JonlibIosAudio));
    if (a == NULL) return 0u;
    a->sample_rate = sr;
    a->cap_frames = sr;
    a->ring = (float *)calloc((size_t)a->cap_frames * 2u, sizeof(float));
    if (a->ring == NULL) { free(a); return 0u; }
    AudioStreamBasicDescription fmt;
    memset(&fmt, 0, sizeof(fmt));
    fmt.mSampleRate = (Float64)sr;
    fmt.mFormatID = kAudioFormatLinearPCM;
    fmt.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
    fmt.mChannelsPerFrame = 2u;
    fmt.mBitsPerChannel = 32u;
    fmt.mFramesPerPacket = 1u;
    fmt.mBytesPerFrame = 8u;
    fmt.mBytesPerPacket = 8u;
    if (AudioQueueNewOutput(&fmt, ios_aq_callback, a, NULL, NULL, 0u, &a->queue) == noErr && a->queue != NULL) {
        for (int i = 0; i < 3; i++) {
            AudioQueueBufferRef buf = NULL;
            if (AudioQueueAllocateBuffer(a->queue, 1024u * 8u, &buf) == noErr && buf != NULL) {
                ios_aq_callback(a, a->queue, buf);
            }
        }
        (void)AudioQueueStart(a->queue, NULL);
    }
    return (uint64_t)(uintptr_t)a;
}

void jonlib_ios_audio_destroy(uint64_t handle) {
    if (handle == 0u) return;
    JonlibIosAudio *a = (JonlibIosAudio *)(uintptr_t)handle;
    if (a->queue != NULL) {
        (void)AudioQueueStop(a->queue, true);
        (void)AudioQueueDispose(a->queue, true);
        a->queue = NULL;
    }
    free(a->ring);
    free(a);
}

uint32_t jonlib_ios_audio_push(uint64_t handle, const float *pcm, size_t sample_count) {
    if (handle == 0u || pcm == NULL || sample_count < 2u) return 0u;
    JonlibIosAudio *a = (JonlibIosAudio *)(uintptr_t)handle;
    uint32_t req = (uint32_t)(sample_count / 2u);
    uint32_t space = a->cap_frames - a->count_frames;
    uint32_t take = req < space ? req : space;
    for (uint32_t i = 0u; i < take; i++) {
        uint32_t di = a->write_pos * 2u;
        a->ring[di] = pcm[i * 2u];
        a->ring[di + 1u] = pcm[i * 2u + 1u];
        a->write_pos = (a->write_pos + 1u) % a->cap_frames;
    }
    a->count_frames += take;
    return take;
}

#else

uint64_t jonlib_ios_app_create(uint32_t w, uint32_t h) { (void)w; (void)h; return 0u; }
void jonlib_ios_app_destroy(uint64_t h) { (void)h; }
uint32_t jonlib_ios_width(uint64_t h) { (void)h; return 0u; }
uint32_t jonlib_ios_height(uint64_t h) { (void)h; return 0u; }
float jonlib_ios_scale(uint64_t h) { (void)h; return 1.0f; }
uint64_t jonlib_ios_now_ns(void) { return 0u; }
uint32_t jonlib_ios_poll_events(uint64_t h, JonlibIosEvent *e, size_t c) { (void)h; (void)e; (void)c; return 0u; }
uint32_t jonlib_ios_poll_gamepads(JonlibIosGamepad *p, size_t c) { (void)p; (void)c; return 0u; }
int32_t jonlib_ios_begin_frame(uint64_t h, uint8_t r, uint8_t g, uint8_t b, uint8_t a) { (void)h; (void)r; (void)g; (void)b; (void)a; return 0; }
int32_t jonlib_ios_submit_batch(uint64_t h, const JonlibIosVertex2D *v, size_t vc, const uint32_t *i, size_t ic, const JonlibIosDrawCmd *c, size_t cc) { (void)h; (void)v; (void)vc; (void)i; (void)ic; (void)c; (void)cc; return 0; }
int32_t jonlib_ios_submit_batch_3d(uint64_t h, const JonlibIosVertex3D *v, size_t vc, const uint32_t *i, size_t ic, const JonlibIosDrawCmd *c, size_t cc, const JonlibIosUniforms3D *u) { (void)h; (void)v; (void)vc; (void)i; (void)ic; (void)c; (void)cc; (void)u; return 0; }
int32_t jonlib_ios_end_frame(uint64_t h) { (void)h; return 0; }
uint64_t jonlib_ios_audio_create(uint32_t sr) { (void)sr; return 0u; }
void jonlib_ios_audio_destroy(uint64_t h) { (void)h; }
uint32_t jonlib_ios_audio_push(uint64_t h, const float *p, size_t s) { (void)h; (void)p; (void)s; return 0u; }

#endif
