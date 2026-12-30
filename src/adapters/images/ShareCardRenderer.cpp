#include "hurbex/adapters/ShareCardRenderer.h"

#include "hurbex/core/Utf8Path.h"

#include <windows.h>
#include <d2d1.h>
#include <dwrite_3.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace hurbex {
namespace {

// COM for the time of one card (any apartment: Direct2D, DirectWrite and WIC work in both).
class ComScope {
public:
    ComScope() : ok_(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {}
    ~ComScope() {
        if (ok_) {
            CoUninitialize();
        }
    }
    ComScope(const ComScope&) = delete;
    ComScope& operator=(const ComScope&) = delete;

private:
    bool ok_;
};

std::wstring wide(const std::string& utf8) { return pathFromUtf8(utf8).wstring(); }

D2D1_COLOR_F colour(std::uint32_t rgb, float alpha = 1.0F) {
    return D2D1::ColorF(static_cast<float>((rgb >> 16) & 0xFF) / 255.0F, static_cast<float>((rgb >> 8) & 0xFF) / 255.0F,
                        static_cast<float>(rgb & 0xFF) / 255.0F, alpha);
}

// Everything needed to draw text with Hurbex's fonts (or Segoe UI when they are missing).
struct Fonts {
    ComPtr<IDWriteFactory5> factory;
    ComPtr<IDWriteFontCollection1> collection; // null: the system fonts

    ComPtr<IDWriteTextFormat> format(const wchar_t* family, DWRITE_FONT_WEIGHT weight, float size,
                                     DWRITE_FONT_STRETCH stretch = DWRITE_FONT_STRETCH_NORMAL) const {
        ComPtr<IDWriteTextFormat> f;
        factory->CreateTextFormat(family, collection.Get(), weight, DWRITE_FONT_STYLE_NORMAL, stretch, size, L"", &f);
        if (f) {
            f->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
        }
        return f;
    }
};

Fonts loadFonts(const std::filesystem::path& folder) {
    Fonts fonts;
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory5),
                        reinterpret_cast<IUnknown**>(fonts.factory.GetAddressOf()));
    if (!fonts.factory) {
        return fonts;
    }
    ComPtr<IDWriteFontSetBuilder1> builder;
    if (FAILED(fonts.factory->CreateFontSetBuilder(&builder))) {
        return fonts;
    }
    std::error_code ec;
    bool any = false;
    for (const auto& entry : std::filesystem::directory_iterator(folder, ec)) {
        if (entry.path().extension() != ".ttf") {
            continue;
        }
        ComPtr<IDWriteFontFile> file;
        if (SUCCEEDED(fonts.factory->CreateFontFileReference(entry.path().c_str(), nullptr, &file)) &&
            SUCCEEDED(builder->AddFontFile(file.Get()))) {
            any = true;
        }
    }
    ComPtr<IDWriteFontSet> set;
    if (any && SUCCEEDED(builder->CreateFontSet(&set))) {
        fonts.factory->CreateFontCollectionFromFontSet(set.Get(), &fonts.collection);
    }
    return fonts;
}

void text(ID2D1RenderTarget& target, const std::string& utf8, IDWriteTextFormat* format, const D2D1_RECT_F& box,
          ID2D1Brush& brush) {
    if (format == nullptr || utf8.empty()) {
        return;
    }
    const std::wstring w = wide(utf8);
    target.DrawText(w.c_str(), static_cast<UINT32>(w.size()), format, box, &brush, D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

// An uncompressed 32-bit TGA (the covers and pictures Hurbex makes, ICoverImages): WIC cannot
// read this format, so it is read here into a WIC bitmap. Null when it is not such a file.
ComPtr<IWICBitmapSource> readTga(IWICImagingFactory& wic, const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (bytes.size() < 18 || bytes[2] != 2 || bytes[16] != 32) {
        return nullptr;
    }
    const UINT width = bytes[12] | (bytes[13] << 8);
    const UINT height = bytes[14] | (bytes[15] << 8);
    const std::size_t stride = static_cast<std::size_t>(width) * 4;
    if (width == 0 || height == 0 || bytes.size() < 18 + stride * height) {
        return nullptr;
    }
    // Blue, green, red, alpha per pixel already; rows from the top when bit 5 of byte 17 is set.
    std::vector<std::uint8_t> pixels(stride * height);
    const bool fromTop = (bytes[17] & 0x20) != 0;
    for (UINT y = 0; y < height; ++y) {
        const std::size_t source = 18 + stride * (fromTop ? y : height - 1 - y);
        std::memcpy(&pixels[stride * y], &bytes[source], stride);
    }
    ComPtr<IWICBitmap> bitmap;
    if (FAILED(wic.CreateBitmapFromMemory(width, height, GUID_WICPixelFormat32bppBGRA, static_cast<UINT>(stride),
                                          static_cast<UINT>(pixels.size()), pixels.data(), &bitmap))) {
        return nullptr; // CreateBitmapFromMemory copies the pixels: `pixels` may go
    }
    return bitmap;
}

// Any picture file: WIC's decoders, or readTga() for Hurbex's own TGA files.
ComPtr<IWICBitmapSource> readPicture(IWICImagingFactory& wic, const std::filesystem::path& file) {
    std::error_code ec;
    if (file.empty() || !std::filesystem::is_regular_file(file, ec)) {
        return nullptr;
    }
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    if (SUCCEEDED(wic.CreateDecoderFromFilename(file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand,
                                                &decoder)) &&
        SUCCEEDED(decoder->GetFrame(0, &frame))) {
        return frame;
    }
    return readTga(wic, file);
}

// The picture scaled to exactly width x height with a good filter (Fant: Direct2D alone would
// only skip pixels), as a Direct2D bitmap of the card. Null on any failure.
ComPtr<ID2D1Bitmap> scaledBitmap(ID2D1RenderTarget& target, IWICImagingFactory& wic, IWICBitmapSource& source,
                                 UINT width, UINT height) {
    ComPtr<IWICBitmapScaler> scaler;
    ComPtr<IWICFormatConverter> converter;
    ComPtr<ID2D1Bitmap> bitmap;
    if (FAILED(wic.CreateBitmapScaler(&scaler)) ||
        FAILED(scaler->Initialize(&source, width, height, WICBitmapInterpolationModeFant)) ||
        FAILED(wic.CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(scaler.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0,
                                     WICBitmapPaletteTypeMedianCut)) ||
        FAILED(target.CreateBitmapFromWicBitmap(converter.Get(), nullptr, &bitmap))) {
        return nullptr;
    }
    return bitmap;
}

// A brush painted with the game's cover, scaled to fill the box (the overflow is cut, like
// background-size: cover) and centred on it. Null when the file is missing or unreadable.
ComPtr<ID2D1BitmapBrush> coverBrush(ID2D1RenderTarget& target, IWICImagingFactory& wic,
                                    const std::filesystem::path& file, const D2D1_RECT_F& box) {
    const ComPtr<IWICBitmapSource> source = readPicture(wic, file);
    UINT width = 0;
    UINT height = 0;
    if (!source || FAILED(source->GetSize(&width, &height)) || width == 0 || height == 0) {
        return nullptr;
    }
    // Shrink first with a good filter (Fant): Direct2D alone would only skip pixels.
    const float boxW = box.right - box.left;
    const float boxH = box.bottom - box.top;
    const float scale = std::max(boxW / static_cast<float>(width), boxH / static_cast<float>(height));
    const auto scaledW = std::max(1U, static_cast<UINT>(static_cast<float>(width) * scale + 0.5F));
    const auto scaledH = std::max(1U, static_cast<UINT>(static_cast<float>(height) * scale + 0.5F));
    const ComPtr<ID2D1Bitmap> bitmap = scaledBitmap(target, wic, *source.Get(), scaledW, scaledH);
    ComPtr<ID2D1BitmapBrush> brush;
    if (!bitmap || FAILED(target.CreateBitmapBrush(bitmap.Get(), &brush))) {
        return nullptr;
    }
    // The brush starts at (0, 0) of the card: move the picture onto the box, centred.
    const float x = box.left - (static_cast<float>(scaledW) - boxW) / 2.0F;
    const float y = box.top - (static_cast<float>(scaledH) - boxH) / 2.0F;
    brush->SetTransform(D2D1::Matrix3x2F::Translation(x, y));
    return brush;
}

// Draws the card into a new 1200 × 630 WIC bitmap (premultiplied BGRA).
ComPtr<IWICBitmap> draw(const ShareCard& card, IWICImagingFactory& wic) {
    constexpr int W = ShareCardRenderer::kWidth;
    constexpr int H = ShareCardRenderer::kHeight;
    ComPtr<IWICBitmap> bitmap;
    ComPtr<ID2D1Factory> d2d;
    ComPtr<ID2D1RenderTarget> target;
    if (FAILED(wic.CreateBitmap(W, H, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bitmap)) ||
        FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2d.GetAddressOf()))) {
        return nullptr;
    }
    const auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                                                    D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    if (FAILED(d2d->CreateWicBitmapRenderTarget(bitmap.Get(), props, &target))) {
        return nullptr;
    }
    const Fonts fonts = loadFonts(card.fontsFolder);
    if (!fonts.factory) {
        return nullptr;
    }
    const std::uint32_t accent = card.games.empty() ? 0x5b4b9a : card.games.front().accent;

    ComPtr<ID2D1SolidColorBrush> white, muted, dark, line;
    target->CreateSolidColorBrush(colour(0xf2f2f2), &white);
    target->CreateSolidColorBrush(colour(0xa3a3a3), &muted);
    target->CreateSolidColorBrush(colour(0x0a0a0a), &dark);
    target->CreateSolidColorBrush(colour(0xffffff, 0.10F), &line);

    target->BeginDraw();
    target->Clear(colour(0x0b0b0b));

    // Glow in the colour of the most played game, like the home screen's ambient light.
    {
        const D2D1_GRADIENT_STOP stops[] = {{0.0F, colour(accent, 0.55F)}, {1.0F, colour(accent, 0.0F)}};
        ComPtr<ID2D1GradientStopCollection> collection;
        ComPtr<ID2D1RadialGradientBrush> glow;
        target->CreateGradientStopCollection(stops, 2, &collection);
        target->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(D2D1::Point2F(900, 120), {}, 620, 460),
                                          collection.Get(), &glow);
        target->FillRectangle(D2D1::RectF(0, 0, W, H), glow.Get());
    }

    // Logo: the Hurbex wordmark (assets/images/logo.tga, next to the fonts folder), 28 px high;
    // the word in the logo's font when the picture is missing.
    {
        UINT logoW = 0;
        UINT logoH = 0;
        const auto source = readPicture(wic, card.fontsFolder.parent_path() / "images" / "logo.tga");
        ComPtr<ID2D1Bitmap> logo;
        if (source && SUCCEEDED(source->GetSize(&logoW, &logoH)) && logoH > 0) {
            const UINT h = 28;
            const UINT w = std::max(1U, logoW * h / logoH);
            logo = scaledBitmap(*target.Get(), wic, *source.Get(), w, h);
            if (logo) {
                target->DrawBitmap(logo.Get(), D2D1::RectF(60, 56, 60.0F + static_cast<float>(w), 56.0F + h));
            }
        }
        if (!logo) {
            const auto word = fonts.format(L"Anybody", DWRITE_FONT_WEIGHT_EXTRA_BOLD, 26, DWRITE_FONT_STRETCH_EXPANDED);
            text(*target.Get(), "HURBEX", word.Get(), D2D1::RectF(60, 50, 400, 90), *white.Get());
        }
    }

    // Player: their photo, or initials in a light circle; name, level and title.
    const auto photoFile = readPicture(wic, card.photo);
    const auto photo = photoFile ? scaledBitmap(*target.Get(), wic, *photoFile.Get(), 124, 124) : nullptr;
    if (photo) {
        target->DrawBitmap(photo.Get(), D2D1::RectF(60, 160, 184, 284));
    } else {
        target->FillEllipse(D2D1::Ellipse(D2D1::Point2F(122, 222), 62, 62), white.Get());
    }
    const auto initials = fonts.format(L"Anybody", DWRITE_FONT_WEIGHT_EXTRA_BOLD, 40, DWRITE_FONT_STRETCH_EXPANDED);
    if (initials) {
        initials->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        initials->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
    text(*target.Get(), photo ? std::string() : card.initials, initials.Get(), D2D1::RectF(60, 160, 184, 284), *dark.Get());
    const auto name = fonts.format(L"Anybody", DWRITE_FONT_WEIGHT_EXTRA_BOLD, 56, DWRITE_FONT_STRETCH_EXPANDED);
    if (name) {
        name->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    }
    text(*target.Get(), card.name, name.Get(), D2D1::RectF(214, 160, 760, 236), *white.Get());
    const auto level = fonts.format(L"Rubik", DWRITE_FONT_WEIGHT_NORMAL, 22);
    text(*target.Get(), card.levelLine, level.Get(), D2D1::RectF(216, 238, 760, 300), *muted.Get());

    // Figures: value in Oxanium, label under it.
    const auto value = fonts.format(L"Oxanium", DWRITE_FONT_WEIGHT_BOLD, 34);
    const auto label = fonts.format(L"Rubik", DWRITE_FONT_WEIGHT_NORMAL, 17);
    for (std::size_t i = 0; i < card.figures.size() && i < 4; ++i) {
        const float x = 60.0F + static_cast<float>(i) * 172.0F;
        text(*target.Get(), card.figures[i].value, value.Get(), D2D1::RectF(x, 340, x + 165, 384), *white.Get());
        text(*target.Get(), card.figures[i].label, label.Get(), D2D1::RectF(x, 388, x + 165, 440), *muted.Get());
    }

    // Most played games: their covers (their colours when there is none), name and playtime under them.
    const auto heading = fonts.format(L"Oxanium", DWRITE_FONT_WEIGHT_BOLD, 15);
    text(*target.Get(), card.gamesTitle, heading.Get(), D2D1::RectF(786, 150, 1160, 176), *muted.Get());
    // Names on two lines at most, cut with "…" (never a half line); the playtime under them.
    const auto gameName = fonts.format(L"Rubik", DWRITE_FONT_WEIGHT_SEMI_BOLD, 15);
    if (gameName) {
        ComPtr<IDWriteInlineObject> ellipsis;
        if (SUCCEEDED(fonts.factory->CreateEllipsisTrimmingSign(gameName.Get(), &ellipsis))) {
            const DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
            gameName->SetTrimming(&trimming, ellipsis.Get());
        }
    }
    const auto caption = fonts.format(L"Oxanium", DWRITE_FONT_WEIGHT_NORMAL, 13);
    for (std::size_t i = 0; i < card.games.size() && i < 3; ++i) {
        const auto& g = card.games[i];
        const float x = 786.0F + static_cast<float>(i) * 132.0F;
        const D2D1_GRADIENT_STOP stops[] = {{0.0F, colour(g.accent)}, {1.0F, colour(g.deep)}};
        ComPtr<ID2D1GradientStopCollection> collection;
        ComPtr<ID2D1LinearGradientBrush> art;
        target->CreateGradientStopCollection(stops, 2, &collection);
        target->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(x, 186), D2D1::Point2F(x + 118, 352)), collection.Get(), &art);
        const auto cover = D2D1::RoundedRect(D2D1::RectF(x, 186, x + 118, 352), 12, 12);
        target->FillRoundedRectangle(cover, art.Get());
        if (const auto picture = coverBrush(*target.Get(), wic, g.cover, cover.rect)) {
            target->FillRoundedRectangle(cover, picture.Get()); // over the gradient (transparent covers)
        }
        target->DrawRoundedRectangle(cover, line.Get(), 1.0F);
        text(*target.Get(), g.name, gameName.Get(), D2D1::RectF(x, 360, x + 118, 398), *white.Get());
        text(*target.Get(), g.caption, caption.Get(), D2D1::RectF(x, 402, x + 118, 430), *muted.Get());
    }

    // Line and footer.
    target->FillRectangle(D2D1::RectF(60, 488, 1140, 489), line.Get());
    const auto footer = fonts.format(L"Rubik", DWRITE_FONT_WEIGHT_NORMAL, 17);
    text(*target.Get(), card.footer, footer.Get(), D2D1::RectF(60, 540, 1140, 580), *muted.Get());

    if (FAILED(target->EndDraw())) {
        return nullptr;
    }
    return bitmap;
}

// Writes the bitmap as PNG into a stream (a file or memory).
bool writePng(IWICImagingFactory& wic, IWICBitmap& bitmap, IStream& stream) {
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> frame;
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    return SUCCEEDED(wic.CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) &&
           SUCCEEDED(encoder->Initialize(&stream, WICBitmapEncoderNoCache)) &&
           SUCCEEDED(encoder->CreateNewFrame(&frame, nullptr)) && SUCCEEDED(frame->Initialize(nullptr)) &&
           SUCCEEDED(frame->SetSize(ShareCardRenderer::kWidth, ShareCardRenderer::kHeight)) &&
           SUCCEEDED(frame->SetPixelFormat(&format)) && SUCCEEDED(frame->WriteSource(&bitmap, nullptr)) &&
           SUCCEEDED(frame->Commit()) && SUCCEEDED(encoder->Commit());
}

} // namespace

bool ShareCardRenderer::savePng(const ShareCard& card, const std::filesystem::path& file) {
    const ComScope com;
    ComPtr<IWICImagingFactory> wic;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) {
        return false;
    }
    const auto bitmap = draw(card, *wic.Get());
    ComPtr<IWICStream> stream;
    return bitmap && SUCCEEDED(wic->CreateStream(&stream)) &&
           SUCCEEDED(stream->InitializeFromFilename(file.c_str(), GENERIC_WRITE)) &&
           writePng(*wic.Get(), *bitmap.Get(), *stream.Get());
}

bool ShareCardRenderer::copyToClipboard(const ShareCard& card) {
    const ComScope com;
    ComPtr<IWICImagingFactory> wic;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) {
        return false;
    }
    const auto bitmap = draw(card, *wic.Get());
    if (!bitmap) {
        return false;
    }
    // 1. CF_DIB: what every Windows program understands (rows from the bottom).
    constexpr UINT stride = kWidth * 4;
    std::string pixels(static_cast<std::size_t>(stride) * kHeight, '\0');
    if (FAILED(bitmap->CopyPixels(nullptr, stride, static_cast<UINT>(pixels.size()),
                                  reinterpret_cast<BYTE*>(pixels.data())))) {
        return false;
    }
    BITMAPINFOHEADER header{};
    header.biSize = sizeof(header);
    header.biWidth = kWidth;
    header.biHeight = kHeight; // positive: bottom-up
    header.biPlanes = 1;
    header.biBitCount = 32;
    header.biCompression = BI_RGB;
    HGLOBAL dib = GlobalAlloc(GMEM_MOVEABLE, sizeof(header) + pixels.size());
    if (dib == nullptr) {
        return false;
    }
    auto* out = static_cast<BYTE*>(GlobalLock(dib));
    std::memcpy(out, &header, sizeof(header));
    for (int y = 0; y < kHeight; ++y) {
        std::memcpy(out + sizeof(header) + static_cast<std::size_t>(y) * stride,
                    pixels.data() + static_cast<std::size_t>(kHeight - 1 - y) * stride, stride);
    }
    GlobalUnlock(dib);

    // 2. "PNG": what browsers and chat apps (Discord…) prefer.
    HGLOBAL png = nullptr;
    ComPtr<IStream> memory;
    if (SUCCEEDED(CreateStreamOnHGlobal(nullptr, FALSE, &memory)) && writePng(*wic.Get(), *bitmap.Get(), *memory.Get())) {
        GetHGlobalFromStream(memory.Get(), &png);
    }

    if (OpenClipboard(nullptr) == FALSE) {
        GlobalFree(dib);
        if (png != nullptr) {
            GlobalFree(png);
        }
        return false;
    }
    EmptyClipboard();
    const bool ok = SetClipboardData(CF_DIB, dib) != nullptr; // the clipboard owns the memory now
    if (!ok) {
        GlobalFree(dib);
    }
    if (png != nullptr && SetClipboardData(RegisterClipboardFormatW(L"PNG"), png) == nullptr) {
        GlobalFree(png);
    }
    CloseClipboard();
    return ok;
}

} // namespace hurbex
