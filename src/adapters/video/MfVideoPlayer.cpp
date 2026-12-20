#include "hurbex/adapters/MfVideoPlayer.h"

#include <windows.h>
#include <dxgiformat.h>
#include <mfapi.h>
#include <mfmediaengine.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <wrl/implements.h>

#include <algorithm>
#include <atomic>
#include <cmath>

using Microsoft::WRL::ComPtr;

namespace hurbex {
namespace {

// The media engine tells about its events here (its own threads): only the end and errors matter.
class EngineEvents final
    : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, IMFMediaEngineNotify> {
public:
    STDMETHODIMP EventNotify(DWORD event, DWORD_PTR, DWORD) override {
        if (event == MF_MEDIA_ENGINE_EVENT_ENDED) {
            ended = true;
        } else if (event == MF_MEDIA_ENGINE_EVENT_ERROR) {
            failed = true;
        }
        return S_OK;
    }
    std::atomic<bool> ended{false};
    std::atomic<bool> failed{false};
};

} // namespace

struct MfVideoPlayer::State {
    bool mfStarted = false;
    ComPtr<EngineEvents> events;
    ComPtr<IMFMediaEngine> engine;
    ComPtr<IWICImagingFactory> wic;
    ComPtr<IWICBitmap> bitmap; // the last picture, BGRA
    UINT width = 0;
    UINT height = 0;
    int maxWidth = 0; // 0 = no limit
    int maxHeight = 0;
};

MfVideoPlayer::MfVideoPlayer() : state_(std::make_unique<State>()) {}

MfVideoPlayer::~MfVideoPlayer() { stop(); }

bool MfVideoPlayer::play(const std::filesystem::path& file, bool sound, int maxWidth, int maxHeight) {
    stop();
    state_->maxWidth = maxWidth;
    state_->maxHeight = maxHeight;
    (void)CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); // already done on the UI thread: harmless
    if (FAILED(MFStartup(MF_VERSION))) {
        return false;
    }
    state_->mfStarted = true;

    ComPtr<IMFMediaEngineClassFactory> factory;
    ComPtr<IMFAttributes> attributes;
    state_->events = Microsoft::WRL::Make<EngineEvents>();
    if (!state_->events || FAILED(CoCreateInstance(CLSID_MFMediaEngineClassFactory, nullptr, CLSCTX_INPROC_SERVER,
                                                   IID_PPV_ARGS(&factory))) ||
        FAILED(MFCreateAttributes(&attributes, 2)) ||
        FAILED(attributes->SetUnknown(MF_MEDIA_ENGINE_CALLBACK, state_->events.Get())) ||
        FAILED(attributes->SetUINT32(MF_MEDIA_ENGINE_VIDEO_OUTPUT_FORMAT, DXGI_FORMAT_B8G8R8A8_UNORM)) ||
        FAILED(factory->CreateInstance(0, attributes.Get(), &state_->engine)) ||
        FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&state_->wic)))) {
        stop();
        return false;
    }
    state_->engine->SetMuted(sound ? FALSE : TRUE);
    BSTR source = SysAllocString(file.wstring().c_str());
    const HRESULT opened = source != nullptr ? state_->engine->SetSource(source) : E_OUTOFMEMORY;
    SysFreeString(source);
    if (FAILED(opened) || FAILED(state_->engine->Play())) {
        stop();
        return false;
    }
    return true;
}

bool MfVideoPlayer::nextFrame(VideoFrame& frame) {
    if (!state_->engine) {
        return false;
    }
    LONGLONG time = 0;
    if (state_->engine->OnVideoStreamTick(&time) != S_OK) {
        return false; // no new picture since the last one
    }
    DWORD width = 0;
    DWORD height = 0;
    if (FAILED(state_->engine->GetNativeVideoSize(&width, &height)) || width == 0 || height == 0) {
        return false;
    }
    if (state_->maxWidth > 0 && state_->maxHeight > 0) { // same shape, at most the size asked
        const double scale = std::min({1.0, static_cast<double>(state_->maxWidth) / width,
                                       static_cast<double>(state_->maxHeight) / height});
        width = std::max<DWORD>(1, static_cast<DWORD>(std::lround(width * scale)));
        height = std::max<DWORD>(1, static_cast<DWORD>(std::lround(height * scale)));
    }
    if (!state_->bitmap || width != state_->width || height != state_->height) {
        state_->bitmap.Reset();
        if (FAILED(state_->wic->CreateBitmap(width, height, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad,
                                             &state_->bitmap))) {
            return false;
        }
        state_->width = width;
        state_->height = height;
    }
    const MFVideoNormalizedRect whole{0.0F, 0.0F, 1.0F, 1.0F};
    const RECT target{0, 0, static_cast<LONG>(width), static_cast<LONG>(height)};
    const MFARGB black{0, 0, 0, 255};
    if (FAILED(state_->engine->TransferVideoFrame(state_->bitmap.Get(), &whole, &target, &black))) {
        return false;
    }

    // BGRA (WIC) -> RGBA (RmlUi); the video is opaque, so premultiplied is the same.
    ComPtr<IWICBitmapLock> lock;
    const WICRect all{0, 0, static_cast<INT>(width), static_cast<INT>(height)};
    UINT stride = 0;
    UINT size = 0;
    BYTE* pixels = nullptr;
    if (FAILED(state_->bitmap->Lock(&all, WICBitmapLockRead, &lock)) || FAILED(lock->GetStride(&stride)) ||
        FAILED(lock->GetDataPointer(&size, &pixels)) || pixels == nullptr) {
        return false;
    }
    frame.width = static_cast<int>(width);
    frame.height = static_cast<int>(height);
    frame.rgba.resize(static_cast<std::size_t>(width) * height * 4);
    for (UINT y = 0; y < height; ++y) {
        const BYTE* in = pixels + static_cast<std::size_t>(y) * stride;
        std::uint8_t* out = frame.rgba.data() + static_cast<std::size_t>(y) * width * 4;
        for (UINT x = 0; x < width; ++x) {
            out[x * 4 + 0] = in[x * 4 + 2];
            out[x * 4 + 1] = in[x * 4 + 1];
            out[x * 4 + 2] = in[x * 4 + 0];
            out[x * 4 + 3] = 255;
        }
    }
    return true;
}

bool MfVideoPlayer::finished() const {
    if (!state_->engine) {
        return true;
    }
    return state_->events->ended || state_->events->failed || state_->engine->IsEnded() != FALSE;
}

void MfVideoPlayer::stop() {
    if (state_->engine) {
        state_->engine->Pause();
        state_->engine->Shutdown();
        state_->engine.Reset();
    }
    state_->bitmap.Reset();
    state_->wic.Reset();
    state_->events.Reset();
    if (state_->mfStarted) {
        MFShutdown();
        state_->mfStarted = false;
    }
}

} // namespace hurbex
