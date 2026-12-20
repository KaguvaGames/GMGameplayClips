// GMGameplayClips on Windows: the game's picture, from Direct3D 11. Everything here runs on the game's thread;
// only the memory of a finished picture goes to the encoder's thread, and comes back through a flag.
#include "win/gc_win.h"
#include "win/gc_blit.h"

#include <array>
#include <atomic>
#include <d3d11.h>

namespace gmgc
{
    using win::ComPtr;
    using win::failed;

    namespace
    {
        constexpr UINT kTargets = D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT;
        constexpr UINT kViewports = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;

        DXGI_FORMAT typed(DXGI_FORMAT f)
        {
            switch (f)
            {
                case DXGI_FORMAT_R8G8B8A8_TYPELESS: return DXGI_FORMAT_R8G8B8A8_UNORM;
                case DXGI_FORMAT_B8G8R8A8_TYPELESS: return DXGI_FORMAT_B8G8R8A8_UNORM;
                case DXGI_FORMAT_B8G8R8X8_TYPELESS: return DXGI_FORMAT_B8G8R8X8_UNORM;
                case DXGI_FORMAT_R10G10B10A2_TYPELESS: return DXGI_FORMAT_R10G10B10A2_UNORM;
                case DXGI_FORMAT_R16G16B16A16_TYPELESS: return DXGI_FORMAT_R16G16B16A16_FLOAT;
                default: return f;
            }
        }

        struct Graphics
        {
            ComPtr<ID3D11Device> dev;
            ComPtr<ID3D11DeviceContext> ctx;
            ComPtr<ID3D11VertexShader> vs;
            ComPtr<ID3D11PixelShader> ps;
            ComPtr<ID3D11Buffer> cb;
            ComPtr<ID3D11SamplerState> smp;
            ComPtr<ID3D11RasterizerState> rs;
            ComPtr<ID3D11BlendState> blend;
            ComPtr<ID3D11DepthStencilState> depth;
            ComPtr<ID3D11Texture2D> screen;    // a copy of the window's picture
            unsigned generation = 0;
        };
        Graphics& gfx()
        {
            static Graphics* g = new Graphics;    // never destroyed: the device may be gone when the program ends
            return *g;
        }

        HRESULT make_texture(ComPtr<ID3D11Texture2D>& tex, DXGI_FORMAT fmt, UINT w, UINT h, D3D11_USAGE usage, UINT bind, UINT cpu)
        {
            D3D11_TEXTURE2D_DESC d{};
            if (tex)
            {
                tex->GetDesc(&d);
                if (d.Format == fmt && d.Width == w && d.Height == h) return S_OK;
                tex.Reset();
            }
            d = {};
            d.Width = w;
            d.Height = h;
            d.MipLevels = d.ArraySize = 1;
            d.Format = fmt;
            d.SampleDesc.Count = 1;
            d.Usage = usage;
            d.BindFlags = bind;
            d.CPUAccessFlags = cpu;
            return gfx().dev->CreateTexture2D(&d, nullptr, &tex);
        }

        // The texture the game draws to now
        bool target(ComPtr<ID3D11Texture2D>& tex, D3D11_TEXTURE2D_DESC& desc, std::string& why)
        {
            if (!gfx().ctx) { why = "Direct3D 11 is not there yet"; return false; }
            ComPtr<ID3D11RenderTargetView> rtv;
            gfx().ctx->OMGetRenderTargets(1, &rtv, nullptr);
            ComPtr<ID3D11Resource> res;
            if (rtv) rtv->GetResource(&res);
            if (!res || FAILED(res.As(&tex))) { why = "there is no picture to read: call gameplay_clip_capture in a Draw event"; return false; }
            tex->GetDesc(&desc);
            return true;
        }

        // Everything blit() changes in GameMaker's context, put back at the end of the scope
        struct Saved
        {
            ID3D11DeviceContext* c;
            ComPtr<ID3D11RenderTargetView> rtv[kTargets];
            ComPtr<ID3D11DepthStencilView> dsv;
            UINT nvp = kViewports;
            D3D11_VIEWPORT vp[kViewports];
            ComPtr<ID3D11RasterizerState> rs;
            ComPtr<ID3D11BlendState> bs;
            FLOAT bf[4] = {};
            UINT mask = 0, ref = 0;
            ComPtr<ID3D11DepthStencilState> ds;
            D3D11_PRIMITIVE_TOPOLOGY topo = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
            ComPtr<ID3D11InputLayout> il;
            ComPtr<ID3D11VertexShader> vs;
            ComPtr<ID3D11PixelShader> ps;
            ComPtr<ID3D11GeometryShader> gs;
            ComPtr<ID3D11Buffer> cb;
            ComPtr<ID3D11ShaderResourceView> srv;
            ComPtr<ID3D11SamplerState> smp;

            explicit Saved(ID3D11DeviceContext* ctx) : c(ctx)
            {
                ID3D11RenderTargetView* r[kTargets] = {};
                c->OMGetRenderTargets(kTargets, r, &dsv);
                for (UINT i = 0; i < kTargets; ++i) rtv[i].Attach(r[i]);
                c->RSGetViewports(&nvp, vp);
                c->RSGetState(&rs);
                c->OMGetBlendState(&bs, bf, &mask);
                c->OMGetDepthStencilState(&ds, &ref);
                c->IAGetPrimitiveTopology(&topo);
                c->IAGetInputLayout(&il);
                c->VSGetShader(&vs, nullptr, nullptr);
                c->PSGetShader(&ps, nullptr, nullptr);
                c->GSGetShader(&gs, nullptr, nullptr);
                c->PSGetConstantBuffers(0, 1, &cb);
                c->PSGetShaderResources(0, 1, &srv);
                c->PSGetSamplers(0, 1, &smp);
            }
            Saved(const Saved&) = delete;
            Saved& operator=(const Saved&) = delete;
            ~Saved()
            {
                ID3D11RenderTargetView* r[kTargets];
                for (UINT i = 0; i < kTargets; ++i) r[i] = rtv[i].Get();
                ID3D11ShaderResourceView* none = nullptr;
                c->PSSetShaderResources(0, 1, &none);
                c->OMSetRenderTargets(kTargets, r, dsv.Get());
                c->RSSetViewports(nvp, vp);
                c->RSSetState(rs.Get());
                c->OMSetBlendState(bs.Get(), bf, mask);
                c->OMSetDepthStencilState(ds.Get(), ref);
                c->IASetPrimitiveTopology(topo);
                c->IASetInputLayout(il.Get());
                c->VSSetShader(vs.Get(), nullptr, 0);
                c->PSSetShader(ps.Get(), nullptr, 0);
                c->GSSetShader(gs.Get(), nullptr, 0);
                c->PSSetConstantBuffers(0, 1, cb.GetAddressOf());
                c->PSSetShaderResources(0, 1, srv.GetAddressOf());
                c->PSSetSamplers(0, 1, smp.GetAddressOf());
            }
        };

        // The copy of the window goes over the surface that is the target, without alpha
        bool blit(std::string& why)
        {
            Graphics& g = gfx();
            ComPtr<ID3D11Texture2D> to;
            D3D11_TEXTURE2D_DESC td{};
            if (!target(to, td, why)) return false;
            ComPtr<ID3D11ShaderResourceView> srv;
            const HRESULT hr = g.dev->CreateShaderResourceView(g.screen.Get(), nullptr, &srv);
            if (FAILED(hr)) { why = failed("CreateShaderResourceView", hr); return false; }
            const Saved saved(g.ctx.Get());
            ID3D11DeviceContext* c = g.ctx.Get();
            const std::int32_t params[4] = {1, 0, 0, 0};
            c->UpdateSubresource(g.cb.Get(), 0, nullptr, params, 0, 0);
            ID3D11RenderTargetView* out = saved.rtv[0].Get();
            c->OMSetRenderTargets(1, &out, nullptr);
            const D3D11_VIEWPORT vp{0, 0, static_cast<float>(td.Width), static_cast<float>(td.Height), 0, 1};
            c->RSSetViewports(1, &vp);
            c->RSSetState(g.rs.Get());
            const FLOAT bf[4] = {1, 1, 1, 1};
            c->OMSetBlendState(g.blend.Get(), bf, 0xFFFFFFFFu);
            c->OMSetDepthStencilState(g.depth.Get(), 0);
            c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            c->IASetInputLayout(nullptr);
            c->VSSetShader(g.vs.Get(), nullptr, 0);
            c->PSSetShader(g.ps.Get(), nullptr, 0);
            c->GSSetShader(nullptr, nullptr, 0);
            c->PSSetConstantBuffers(0, 1, g.cb.GetAddressOf());
            c->PSSetSamplers(0, 1, g.smp.GetAddressOf());
            c->PSSetShaderResources(0, 1, srv.GetAddressOf());
            c->Draw(3, 0);
            return true;
        }

        class D3dGrabber final : public Grabber
        {
        public:
            ~D3dGrabber() override { drop(); }
            bool packed() const override { return true; }
            double memory() const override
            {
                double n = 0;
                for (const Slot& s : slots_)
                    if (s.tex) n += static_cast<double>(w_) * h_ * 4;
                return n;
            }

            bool submit(int width, int height, std::int64_t pts, std::string& why) override
            {
                poll(false);
                ComPtr<ID3D11Texture2D> from;
                D3D11_TEXTURE2D_DESC d{};
                if (!target(from, d, why)) return false;
                if (generation_ != gfx().generation) { drop(); generation_ = gfx().generation; }
                if (d.Width != static_cast<UINT>(width / 4) || d.Height != static_cast<UINT>(height * 3 / 2)) { why = "the packed surface has the wrong size"; return false; }
                Slot* s = nullptr;
                for (Slot& i : slots_)
                    if (i.state == Free) { s = &i; break; }
                if (!s) return false;    // the encoder is behind
                const HRESULT hr = make_texture(s->tex, typed(d.Format), d.Width, d.Height, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ);
                if (FAILED(hr)) { why = failed("CreateTexture2D", hr); return false; }
                w_ = d.Width;
                h_ = d.Height;
                gfx().ctx->CopyResource(s->tex.Get(), from.Get());
                s->state = Waiting;
                s->pts = pts;
                s->order = ++order_;
                return true;
            }

            void poll(bool all) override
            {
                ID3D11DeviceContext* c = gfx().ctx.Get();
                if (!c || generation_ != gfx().generation) return;
                for (Slot& s : slots_)
                    if (s.state == Mapped && s.back->load()) { c->Unmap(s.tex.Get(), 0); s.state = Free; }
                for (;;)
                {
                    Slot* s = nullptr;    // the oldest: pictures go out in order
                    for (Slot& i : slots_)
                        if (i.state == Waiting && (!s || i.order < s->order)) s = &i;
                    if (!s) return;
                    D3D11_MAPPED_SUBRESOURCE m{};
                    const HRESULT hr = c->Map(s->tex.Get(), 0, D3D11_MAP_READ, all ? 0u : static_cast<UINT>(D3D11_MAP_FLAG_DO_NOT_WAIT), &m);
                    if (hr == DXGI_ERROR_WAS_STILL_DRAWING) return;
                    if (FAILED(hr)) { s->state = Free; continue; }
                    s->state = Mapped;
                    s->back = std::make_shared<std::atomic<bool>>(false);
                    Frame f;
                    f.pts = s->pts;
                    f.nv12 = static_cast<const std::uint8_t*>(m.pData);
                    f.stride = static_cast<int>(m.RowPitch);
                    const auto back = s->back;
                    const ComPtr<ID3D11Texture2D> tex = s->tex;    // the memory stays there for the encoder, also when this object goes first
                    f.hold = std::shared_ptr<void>(m.pData, [back, tex](void*) { back->store(true); });
                    sink(std::move(f));
                }
            }

        private:
            enum State { Free, Waiting, Mapped };
            struct Slot
            {
                ComPtr<ID3D11Texture2D> tex;
                State state = Free;
                std::int64_t pts = 0, order = 0;
                std::shared_ptr<std::atomic<bool>> back;
            };
            void drop() { for (Slot& s : slots_) s = Slot(); }
            std::array<Slot, 8> slots_;
            std::int64_t order_ = 0;
            unsigned generation_ = 0;
            UINT w_ = 0, h_ = 0;
        };
    }

    std::int32_t platform::set_graphics(void* device, void* context)
    {
        Graphics& g = gfx();
        auto* dev = static_cast<ID3D11Device*>(device);
        auto* ctx = static_cast<ID3D11DeviceContext*>(context);
        if (!dev || !ctx) return GraphicsFailed;
        if (g.dev.Get() == dev && g.ctx.Get() == ctx) return Ok;
        const unsigned generation = g.generation + 1;
        g = Graphics();
        g.generation = generation;
        D3D11_BUFFER_DESC bd{};
        bd.ByteWidth = 16;
        bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        D3D11_SAMPLER_DESC sd{};
        sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
        sd.MaxLOD = D3D11_FLOAT32_MAX;
        sd.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        D3D11_RASTERIZER_DESC rd{};
        rd.FillMode = D3D11_FILL_SOLID;
        rd.CullMode = D3D11_CULL_NONE;
        rd.DepthClipEnable = TRUE;
        D3D11_BLEND_DESC ld{};
        ld.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        D3D11_DEPTH_STENCIL_DESC dd{};
        dd.DepthFunc = D3D11_COMPARISON_ALWAYS;
        if (FAILED(dev->CreateVertexShader(gc_blit_vs, sizeof gc_blit_vs, nullptr, &g.vs)) || FAILED(dev->CreatePixelShader(gc_blit_ps, sizeof gc_blit_ps, nullptr, &g.ps))
            || FAILED(dev->CreateBuffer(&bd, nullptr, &g.cb)) || FAILED(dev->CreateSamplerState(&sd, &g.smp)) || FAILED(dev->CreateRasterizerState(&rd, &g.rs))
            || FAILED(dev->CreateBlendState(&ld, &g.blend)) || FAILED(dev->CreateDepthStencilState(&dd, &g.depth)))
            return GraphicsFailed;
        g.dev = dev;
        g.ctx = ctx;
        return Ok;
    }

    std::int32_t platform::copy_screen(int step, int, int, std::string& why)
    {
        Graphics& g = gfx();
        if (step == 1) return g.screen && blit(why) ? 1 : static_cast<std::int32_t>(GraphicsFailed);
        ComPtr<ID3D11Texture2D> from;
        D3D11_TEXTURE2D_DESC d{};
        if (!target(from, d, why)) return GraphicsFailed;
        const DXGI_FORMAT f = typed(d.Format);
        const HRESULT hr = make_texture(g.screen, f, d.Width, d.Height, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET, 0);
        if (FAILED(hr)) { why = failed("CreateTexture2D", hr); return GraphicsFailed; }
        if (d.SampleDesc.Count > 1) g.ctx->ResolveSubresource(g.screen.Get(), 0, from.Get(), 0, f);
        else g.ctx->CopyResource(g.screen.Get(), from.Get());
        return 1;
    }

    bool platform::target_swapped()
    {
        ComPtr<ID3D11Texture2D> t;
        D3D11_TEXTURE2D_DESC d{};
        std::string no;
        if (!target(t, d, no)) return false;
        const DXGI_FORMAT f = typed(d.Format);
        return f == DXGI_FORMAT_B8G8R8A8_UNORM || f == DXGI_FORMAT_B8G8R8X8_UNORM;
    }

    std::unique_ptr<Grabber> platform::grabber() { return std::make_unique<D3dGrabber>(); }
}
