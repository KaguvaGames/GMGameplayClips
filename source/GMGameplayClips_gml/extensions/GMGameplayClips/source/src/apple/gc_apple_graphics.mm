// GMGameplayClips on Mac and iPhone: the picture goes straight from OpenGL into a CVPixelBuffer that the encoder reads. Nothing comes back
// to the processor. Mac: glBlitFramebuffer. iPhone (OpenGL ES 2): a rectangle with a small shader, from the surface's own texture
// (the screen: a copy into a texture first).
#define GL_SILENCE_DEPRECATION
#define GLES_SILENCE_DEPRECATION
#include "core/gc_types.h"

#import <CoreVideo/CoreVideo.h>
#import <Foundation/Foundation.h>
#import <TargetConditionals.h>
#if TARGET_OS_IPHONE
#import <OpenGLES/EAGL.h>
#import <OpenGLES/ES2/gl.h>
#import <OpenGLES/ES2/glext.h>
#else
#import <IOSurface/IOSurface.h>
#import <OpenGL/CGLIOSurface.h>
#import <OpenGL/OpenGL.h>
#import <OpenGL/gl.h>
#import <OpenGL/glext.h>
#endif

#include <deque>
#include <vector>

namespace gmgc
{
    namespace
    {
        struct Box { int x, y, w, h; };
        // Where the picture goes in the video: whole, with bars when the shapes differ by more than 2 %
        Box fit(int sw, int sh, int w, int h)
        {
            const double shape = static_cast<double>(sw) * h / (static_cast<double>(sh) * w);
            Box b{0, 0, w, h};
            if (shape > 1.02) { b.h = static_cast<int>(h / shape / 2) * 2; b.y = (h - b.h) / 2; }
            else if (shape < 0.98) { b.w = static_cast<int>(w * shape / 2) * 2; b.x = (w - b.w) / 2; }
            return b;
        }

        class AppleGrabber final : public Grabber
        {
        public:
            ~AppleGrabber() override
            {
                drop();
                if (context())
                {
#if TARGET_OS_IPHONE
                    if (program_) glDeleteProgram(program_);
                    if (copy_) glDeleteTextures(1, &copy_);
                    if (own_) glDeleteTextures(1, &own_);
#else
                    if (tex_) glDeleteTextures(1, &tex_);
                    if (flat_fbo_) glDeleteFramebuffers(1, &flat_fbo_);
                    if (flat_) glDeleteTextures(1, &flat_);
#endif
                    if (fbo_) glDeleteFramebuffers(1, &fbo_);
                }
#if TARGET_OS_IPHONE
                if (cache_) CFRelease(cache_);
#endif
            }
            bool packed() const override { return false; }
            double memory() const override { return static_cast<double>(made_) * width_ * height_ * 4; }

            bool submit(int width, int height, std::int64_t pts, std::string& why) override
            {
                poll(false);
                if (!context()) { why = "there is no OpenGL context: call gameplay_clip_capture in a Draw event"; return false; }
                if (!pool(width, height)) { why = "no memory for pictures"; return false; }
                CVPixelBufferRef p = nullptr;
                const CVReturn r = CVPixelBufferPoolCreatePixelBufferWithAuxAttributes(nullptr, pool_, (__bridge CFDictionaryRef)@{(__bridge NSString*)kCVPixelBufferPoolAllocationThresholdKey: @8}, &p);
                if (r == kCVReturnWouldExceedAllocationThreshold) { made_ = 8; return false; }    // the encoder is behind
                if (r != kCVReturnSuccess) { why = "no memory for pictures"; return false; }
                made_ = std::max(made_, static_cast<int>(waiting_.size()) + 3);
                CVBufferSetAttachment(p, kCVImageBufferColorPrimariesKey, kCVImageBufferColorPrimaries_ITU_R_709_2, kCVAttachmentMode_ShouldPropagate);
                CVBufferSetAttachment(p, kCVImageBufferTransferFunctionKey, kCVImageBufferTransferFunction_ITU_R_709_2, kCVAttachmentMode_ShouldPropagate);
                CVBufferSetAttachment(p, kCVImageBufferYCbCrMatrixKey, kCVImageBufferYCbCrMatrix_ITU_R_709_2, kCVAttachmentMode_ShouldPropagate);
                if (!draw(p, why)) { CVPixelBufferRelease(p); return false; }
                Waiting w{p, pts, {}};
#if TARGET_OS_IPHONE
                w.fence = glFenceSyncAPPLE(GL_SYNC_GPU_COMMANDS_COMPLETE_APPLE, 0);
#else
                glGenFencesAPPLE(1, &w.fence);
                glSetFenceAPPLE(w.fence);
#endif
                glFlush();
                waiting_.push_back(w);
                return true;
            }

            void poll(bool all) override
            {
                if (waiting_.empty() || !context()) return;
                while (!waiting_.empty())
                {
                    const Waiting w = waiting_.front();
#if TARGET_OS_IPHONE
                    const GLenum r = glClientWaitSyncAPPLE(w.fence, all ? GL_SYNC_FLUSH_COMMANDS_BIT_APPLE : 0, all ? 1000000000ull : 0);
                    if (r == GL_TIMEOUT_EXPIRED_APPLE && !all) return;
                    glDeleteSyncAPPLE(w.fence);
#else
                    if (!all && !glTestFenceAPPLE(w.fence)) return;
                    if (all) glFinishFenceAPPLE(w.fence);
                    glDeleteFencesAPPLE(1, &w.fence);
#endif
                    waiting_.pop_front();
                    Frame f;
                    f.pts = w.pts;
                    f.system = w.picture;
                    f.hold = std::shared_ptr<void>(w.picture, [](void* p) { CVPixelBufferRelease(static_cast<CVPixelBufferRef>(p)); });
                    sink(std::move(f));
                }
            }

        private:
#if TARGET_OS_IPHONE
            using Fence = GLsync;
            static bool context() { return [EAGLContext currentContext] != nil; }
#else
            using Fence = GLuint;
            static bool context() { return CGLGetCurrentContext() != nullptr; }
#endif
            struct Waiting { CVPixelBufferRef picture; std::int64_t pts; Fence fence; };

            void drop()
            {
                for (const Waiting& w : waiting_) CVPixelBufferRelease(w.picture);
                waiting_.clear();
                if (pool_) CFRelease(pool_);
                pool_ = nullptr;
            }
            bool pool(int w, int h)
            {
                if (pool_ && w == width_ && h == height_) return true;
                drop();
                NSDictionary* a = @{
                    (__bridge NSString*)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA), (__bridge NSString*)kCVPixelBufferWidthKey: @(w), (__bridge NSString*)kCVPixelBufferHeightKey: @(h),
                    (__bridge NSString*)kCVPixelBufferIOSurfacePropertiesKey: @{},
#if TARGET_OS_IPHONE
                    (__bridge NSString*)kCVPixelBufferOpenGLESCompatibilityKey: @YES
#else
                    (__bridge NSString*)kCVPixelBufferOpenGLCompatibilityKey: @YES
#endif
                };
                width_ = w;
                height_ = h;
                made_ = 0;
                return CVPixelBufferPoolCreate(nullptr, nullptr, (__bridge CFDictionaryRef)a, &pool_) == kCVReturnSuccess;
            }

#if TARGET_OS_IPHONE
            bool setup(std::string& why)
            {
                if (program_) return true;
                if (CVOpenGLESTextureCacheCreate(nullptr, nullptr, [EAGLContext currentContext], nullptr, &cache_) != kCVReturnSuccess) { why = "no texture cache"; return false; }
                const char* vs = "attribute vec4 a;varying vec2 v;void main(){gl_Position=vec4(a.xy,0.0,1.0);v=a.zw;}";
                const char* fs = "precision mediump float;varying highp vec2 v;uniform sampler2D t;void main(){gl_FragColor=vec4(texture2D(t,v).rgb,1.0);}";
                const GLuint p = glCreateProgram();
                for (int i = 0; i < 2; ++i)
                {
                    const GLuint s = glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
                    glShaderSource(s, 1, i ? &fs : &vs, nullptr);
                    glCompileShader(s);
                    glAttachShader(p, s);
                    glDeleteShader(s);
                }
                glBindAttribLocation(p, 0, "a");
                glLinkProgram(p);
                GLint ok = 0;
                glGetProgramiv(p, GL_LINK_STATUS, &ok);
                if (!ok) { glDeleteProgram(p); why = "the copy shader doesn't compile"; return false; }
                program_ = p;
                glGenTextures(1, &copy_);
                glGenFramebuffers(1, &fbo_);
                return true;
            }

            bool draw(CVPixelBufferRef to, std::string& why)
            {
                // everything that changes is put back: GameMaker remembers what it set and doesn't look again
                GLint fbo, program, unit, tex, buffer, view[4], vao = 0, on0, size0, type0, norm0, stride0, buffer0;
                GLboolean mask[4];
                GLfloat clear[4];
                void* pointer0 = nullptr;
                glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
                glGetIntegerv(GL_CURRENT_PROGRAM, &program);
                glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
                glGetIntegerv(GL_VIEWPORT, view);
                glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &buffer);
                glGetIntegerv(GL_VERTEX_ARRAY_BINDING_OES, &vao);
                glGetBooleanv(GL_COLOR_WRITEMASK, mask);
                glGetFloatv(GL_COLOR_CLEAR_VALUE, clear);
                static const GLenum kinds[5] = {GL_BLEND, GL_SCISSOR_TEST, GL_CULL_FACE, GL_DEPTH_TEST, GL_STENCIL_TEST};
                GLboolean had[5];
                for (int i = 0; i < 5; ++i) had[i] = glIsEnabled(kinds[i]);
                glActiveTexture(GL_TEXTURE0);
                glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex);
                glBindVertexArrayOES(0);
                glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &on0);
                glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_SIZE, &size0);
                glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_TYPE, &type0);
                glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_NORMALIZED, &norm0);
                glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_STRIDE, &stride0);
                glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &buffer0);
                glGetVertexAttribPointerv(0, GL_VERTEX_ATTRIB_ARRAY_POINTER, &pointer0);

                bool ok = setup(why);
                CVOpenGLESTextureRef out = nullptr;
                if (ok)
                {
                    // a surface: its own texture is read as it is (on an iPhone a copy waited ~6 ms a frame for the graphics chip). The screen: a copy
                    const int sw = view[2], sh = view[3];
                    GLint kind = 0, name = 0;
                    if (!screen && view[0] == 0 && view[1] == 0 && fbo)
                    {
                        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &kind);
                        if (kind == GL_TEXTURE) glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &name);
                    }
                    const GLuint from = name > 0 ? static_cast<GLuint>(name) : copy_;
                    if (from == copy_)
                    {
                        glBindTexture(GL_TEXTURE_2D, copy_);
                        if (sw != copy_w_ || sh != copy_h_)
                        {
                            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                            glCopyTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, view[0], view[1], sw, sh, 0);
                            copy_w_ = sw;
                            copy_h_ = sh;
                        }
                        else glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, view[0], view[1], sw, sh);
                    }
                    // and from there into the encoder's picture
                    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
                    if (!slow_)
                    {
                        const CVReturn r = CVOpenGLESTextureCacheCreateTextureFromImage(nullptr, cache_, to, nullptr, GL_TEXTURE_2D, GL_RGBA, width_, height_, GL_BGRA_EXT, GL_UNSIGNED_BYTE, 0, &out);
                        GLenum state = 0;
                        if (r == kCVReturnSuccess && out)
                        {
                            glBindTexture(CVOpenGLESTextureGetTarget(out), CVOpenGLESTextureGetName(out));
                            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, CVOpenGLESTextureGetTarget(out), CVOpenGLESTextureGetName(out), 0);
                            state = glCheckFramebufferStatus(GL_FRAMEBUFFER);
                        }
                        if (state != GL_FRAMEBUFFER_COMPLETE)
                        {
                            NSLog(@"GMGameplayClips: pictures go through the processor (%d, %x)", r, state);
                            slow_ = true;
                            glGenTextures(1, &own_);
                        }
                    }
                    if (slow_)    // the simulator: draw into a texture of our own and read it back
                    {
                        glBindTexture(GL_TEXTURE_2D, own_);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width_, height_, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
                        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, own_, 0);
                        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { why = "the encoder's picture can't be drawn to"; ok = false; }
                    }
                    glBindTexture(GL_TEXTURE_2D, from);
                    if (ok)
                    {
                        for (const GLenum k : kinds) glDisable(k);
                        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
                        const Box b = fit(sw, sh, width_, height_);
                        glViewport(0, 0, width_, height_);
                        glClearColor(0, 0, 0, 1);
                        glClear(GL_COLOR_BUFFER_BIT);
                        glViewport(b.x, b.y, b.w, b.h);
                        // row 0 of the encoder's picture is the top; the window's is the bottom, a surface's the top
                        const GLfloat t = screen ? 1.0f : 0.0f, e = 1.0f - t;
                        const GLfloat quad[16] = {-1, -1, 0, t, 1, -1, 1, t, -1, 1, 0, e, 1, 1, 1, e};
                        glUseProgram(program_);
                        glBindBuffer(GL_ARRAY_BUFFER, 0);
                        glEnableVertexAttribArray(0);
                        glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 0, quad);
                        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
                        if (slow_) read_back(to);
                    }
                }
                if (out) CFRelease(out);
                if (cache_) CVOpenGLESTextureCacheFlush(cache_, 0);

                glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(buffer0));
                if (size0 > 0 && (buffer0 || pointer0)) glVertexAttribPointer(0, size0, static_cast<GLenum>(type0), static_cast<GLboolean>(norm0), stride0, pointer0);
                if (on0) glEnableVertexAttribArray(0);
                else glDisableVertexAttribArray(0);
                glBindVertexArrayOES(static_cast<GLuint>(vao));
                glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(buffer));
                for (int i = 0; i < 5; ++i) if (had[i]) glEnable(kinds[i]); else glDisable(kinds[i]);
                glColorMask(mask[0], mask[1], mask[2], mask[3]);
                glClearColor(clear[0], clear[1], clear[2], clear[3]);
                glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(tex));
                glActiveTexture(static_cast<GLenum>(unit));
                glUseProgram(static_cast<GLuint>(program));
                glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(fbo));
                glViewport(view[0], view[1], view[2], view[3]);
                return ok;
            }
            void read_back(CVPixelBufferRef to)
            {
                std::vector<std::uint8_t> px(static_cast<std::size_t>(width_) * height_ * 4);
                glReadPixels(0, 0, width_, height_, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
                if (CVPixelBufferLockBaseAddress(to, 0) != kCVReturnSuccess) return;
                auto* d = static_cast<std::uint8_t*>(CVPixelBufferGetBaseAddress(to));
                const std::size_t stride = CVPixelBufferGetBytesPerRow(to);
                for (int y = 0; y < height_; ++y)
                {
                    const std::uint8_t* s = &px[static_cast<std::size_t>(y) * width_ * 4];
                    std::uint8_t* o = d + static_cast<std::size_t>(y) * stride;
                    for (int x = 0; x < width_; ++x, s += 4, o += 4) { o[0] = s[2]; o[1] = s[1]; o[2] = s[0]; o[3] = 255; }
                }
                CVPixelBufferUnlockBaseAddress(to, 0);
            }
            CVOpenGLESTextureCacheRef cache_ = nullptr;
            GLuint program_ = 0, copy_ = 0, own_ = 0;
            bool slow_ = false;
            int copy_w_ = 0, copy_h_ = 0;
#else
            bool draw(CVPixelBufferRef to, std::string& why)
            {
                GLint from, into, view[4], rect, samples = 0;
                GLboolean mask[4];
                GLfloat clear[4];
                glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &from);
                glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &into);
                glGetIntegerv(GL_VIEWPORT, view);
                glGetIntegerv(GL_TEXTURE_BINDING_RECTANGLE_ARB, &rect);
                glGetIntegerv(GL_SAMPLES, &samples);
                glGetBooleanv(GL_COLOR_WRITEMASK, mask);
                glGetFloatv(GL_COLOR_CLEAR_VALUE, clear);
                const GLboolean cut = glIsEnabled(GL_SCISSOR_TEST);
                if (!fbo_) { glGenFramebuffers(1, &fbo_); glGenTextures(1, &tex_); }
                glDisable(GL_SCISSOR_TEST);
                glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
                glClearColor(0, 0, 0, 1);

                const int sw = view[2], sh = view[3];
                int x = view[0], y = view[1];
                GLuint source = static_cast<GLuint>(into);
                if (samples > 1)    // antialiasing: first to a plain picture of the same size
                {
                    if (!flat_fbo_) { glGenFramebuffers(1, &flat_fbo_); glGenTextures(1, &flat_); }
                    glBindTexture(GL_TEXTURE_RECTANGLE_ARB, flat_);
                    if (sw != flat_w_ || sh != flat_h_) glTexImage2D(GL_TEXTURE_RECTANGLE_ARB, 0, GL_RGBA8, sw, sh, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, nullptr);
                    flat_w_ = sw;
                    flat_h_ = sh;
                    glBindFramebuffer(GL_READ_FRAMEBUFFER, source);
                    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, flat_fbo_);
                    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_RECTANGLE_ARB, flat_, 0);
                    glBlitFramebuffer(x, y, x + sw, y + sh, 0, 0, sw, sh, GL_COLOR_BUFFER_BIT, GL_NEAREST);
                    source = flat_fbo_;
                    x = y = 0;
                }
                glBindTexture(GL_TEXTURE_RECTANGLE_ARB, tex_);
                const CGLError e = CGLTexImageIOSurface2D(CGLGetCurrentContext(), GL_TEXTURE_RECTANGLE_ARB, GL_RGBA8, width_, height_, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, CVPixelBufferGetIOSurface(to), 0);
                glBindFramebuffer(GL_READ_FRAMEBUFFER, source);
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo_);
                glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_RECTANGLE_ARB, tex_, 0);
                const bool ok = e == kCGLNoError && glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
                if (ok)
                {
                    const Box b = fit(sw, sh, width_, height_);
                    glViewport(0, 0, width_, height_);
                    if (b.w != width_ || b.h != height_) glClear(GL_COLOR_BUFFER_BIT);
                    // row 0 of the encoder's picture is the top; the window's is the bottom, a surface's the top
                    const bool turn = screen;
                    glBlitFramebuffer(x, turn ? y + sh : y, x + sw, turn ? y : y + sh, b.x, b.y, b.x + b.w, b.y + b.h, GL_COLOR_BUFFER_BIT, GL_LINEAR);
                }
                else why = "the encoder's picture can't be drawn to (" + std::to_string(e) + ")";

                glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(from));
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(into));
                glBindTexture(GL_TEXTURE_RECTANGLE_ARB, static_cast<GLuint>(rect));
                if (cut) glEnable(GL_SCISSOR_TEST);
                glColorMask(mask[0], mask[1], mask[2], mask[3]);
                glClearColor(clear[0], clear[1], clear[2], clear[3]);
                glViewport(view[0], view[1], view[2], view[3]);
                return ok;
            }
            GLuint tex_ = 0, flat_ = 0, flat_fbo_ = 0;
            int flat_w_ = 0, flat_h_ = 0;
#endif
            GLuint fbo_ = 0;
            CVPixelBufferPoolRef pool_ = nullptr;
            std::deque<Waiting> waiting_;
            int width_ = 0, height_ = 0, made_ = 0;
        };
    }

    std::unique_ptr<Grabber> platform::grabber() { return std::make_unique<AppleGrabber>(); }
    std::int32_t platform::set_graphics(void*, void*) { return Ok; }
    std::int32_t platform::copy_screen(int, int, int, std::string& why) { why = "not needed here"; return NotSupported; }
    bool platform::target_swapped() { return false; }
}
