#include "hurbex/adapters/WicImageDecoder.h"

#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <fstream>

using Microsoft::WRL::ComPtr;

namespace hurbex {

// First under a temporary name, then renamed over the old file. The screen never reads a half-written cover (it would stay empty, see CoverRetry.h).
bool writeWhole(const std::filesystem::path& file, const std::vector<std::uint8_t>& bytes) {
    std::filesystem::path temp = file;
    temp += L".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!out) {
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(temp, file, ec); // replaces the old file
    if (ec) {
        std::filesystem::remove(temp, ec);
        return false;
    }
    return true;
}

CropRect centreCrop(int width, int height, double ratio) {
    if (width <= 0 || height <= 0 || ratio <= 0) {
        return {};
    }
    CropRect r{0, 0, width, height};
    if (static_cast<double>(width) / height > ratio) {
        r.width = std::max(1, static_cast<int>(std::lround(height * ratio))); // too wide: cut the sides
        r.x = (width - r.width) / 2;
    } else {
        r.height = std::max(1, static_cast<int>(std::lround(width / ratio))); // too tall: cut top and bottom
        r.y = (height - r.height) / 2;
    }
    return r;
}

std::vector<std::uint8_t> encodeTga(const DecodedImage& image) {
    std::vector<std::uint8_t> out(18, 0);
    out[2] = 2; // uncompressed true colour
    out[12] = static_cast<std::uint8_t>(image.width & 0xFF);
    out[13] = static_cast<std::uint8_t>((image.width >> 8) & 0xFF);
    out[14] = static_cast<std::uint8_t>(image.height & 0xFF);
    out[15] = static_cast<std::uint8_t>((image.height >> 8) & 0xFF);
    out[16] = 32;   // bits per pixel
    out[17] = 0x28; // 8 alpha bits, rows from the top
    out.reserve(out.size() + image.rgba.size());
    for (std::size_t i = 0; i + 3 < image.rgba.size(); i += 4) {
        out.push_back(image.rgba[i + 2]); // TGA stores blue, green, red, alpha
        out.push_back(image.rgba[i + 1]);
        out.push_back(image.rgba[i]);
        out.push_back(image.rgba[i + 3]);
    }
    return out;
}

void roundCorners(DecodedImage& image, float radius) {
    const int r = static_cast<int>(std::ceil(radius));
    for (int y = 0; y < image.height; ++y) {
        for (int x = 0; x < image.width; ++x) {
            // Distance to the centre of the corner circle, for the pixels inside a corner square.
            const float cx = x < r ? radius - 0.5F : (x >= image.width - r ? static_cast<float>(image.width) - radius - 0.5F : -1);
            const float cy = y < r ? radius - 0.5F : (y >= image.height - r ? static_cast<float>(image.height) - radius - 0.5F : -1);
            if (cx < 0 || cy < 0) {
                continue;
            }
            const float d = std::hypot(static_cast<float>(x) - cx, static_cast<float>(y) - cy);
            const float keep = std::clamp(radius - d + 0.5F, 0.0F, 1.0F); // 1 inside, 0 outside, soft edge
            auto& alpha = image.rgba[(static_cast<std::size_t>(y) * image.width + x) * 4 + 3];
            alpha = static_cast<std::uint8_t>(std::lround(alpha * keep));
        }
    }
}

bool roundTgaCorners(const std::filesystem::path& file, float radius) {
    std::ifstream in(file, std::ios::binary);
    std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    if (bytes.size() < 18 || bytes[2] != 2 || bytes[16] != 32 || (bytes[17] & 0x20) == 0) {
        return false; // not an uncompressed 32-bit TGA with rows from the top
    }
    DecodedImage image;
    image.width = bytes[12] | (bytes[13] << 8);
    image.height = bytes[14] | (bytes[15] << 8);
    const std::size_t size = static_cast<std::size_t>(image.width) * image.height * 4;
    if (bytes.size() < 18 + size) {
        return false;
    }
    image.rgba.resize(size);
    for (std::size_t i = 0; i < size; i += 4) { // BGRA -> RGBA
        image.rgba[i] = bytes[18 + i + 2];
        image.rgba[i + 1] = bytes[18 + i + 1];
        image.rgba[i + 2] = bytes[18 + i];
        image.rgba[i + 3] = bytes[18 + i + 3];
    }
    roundCorners(image, radius);
    return writeWhole(file, encodeTga(image));
}

void fadeBottomToBlack(DecodedImage& image, double share) {
    const int rows = std::clamp(static_cast<int>(std::lround(image.height * share)), 0, image.height);
    for (int r = 0; r < rows; ++r) {
        // r = 0: the first faded row (almost untouched) ... rows - 1: the bottom row (black).
        const double t = static_cast<double>(r + 1) / rows;
        const double keep = 1.0 - t * t * (3.0 - 2.0 * t); // smoothstep: no visible start or end
        const int y = image.height - rows + r;
        for (int x = 0; x < image.width; ++x) {
            const std::size_t i = (static_cast<std::size_t>(y) * image.width + x) * 4;
            for (std::size_t c = 0; c < 3; ++c) {
                image.rgba[i + c] = static_cast<std::uint8_t>(std::lround(image.rgba[i + c] * keep));
            }
        }
    }
}

namespace {

// How a photo must be turned to be upright: written by phones and cameras in the EXIF part.
WICBitmapTransformOptions turnOf(IWICBitmapFrameDecode& frame) {
    ComPtr<IWICMetadataQueryReader> reader;
    PROPVARIANT value;
    PropVariantInit(&value);
    WICBitmapTransformOptions turn = WICBitmapTransformRotate0;
    if (SUCCEEDED(frame.GetMetadataQueryReader(&reader)) &&
        SUCCEEDED(reader->GetMetadataByName(L"/app1/ifd/{ushort=274}", &value)) && value.vt == VT_UI2) {
        switch (value.uiVal) {
        case 3: turn = WICBitmapTransformRotate180; break;
        case 6: turn = WICBitmapTransformRotate90; break;
        case 8: turn = WICBitmapTransformRotate270; break;
        default: break; // 1 = already upright; the mirrored ones (2, 4, 5, 7) are not used by cameras
        }
    }
    PropVariantClear(&value);
    return turn;
}

} // namespace

std::optional<DecodedImage> WicImageDecoder::decodeCropped(const std::filesystem::path& file, int width, int height,
                                                           DecodeOptions options) {
    // WIC is COM: it needs COM started on this thread (a worker thread: multithreaded).
    const HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool mustUninit = SUCCEEDED(init); // RPC_E_CHANGED_MODE: already started, differently
    std::optional<DecodedImage> result;
    {
        ComPtr<IWICImagingFactory> factory;
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICBitmapClipper> clipper;
        ComPtr<IWICBitmapScaler> scaler;
        ComPtr<IWICFormatConverter> converter;
        ComPtr<IWICBitmap> held;
        ComPtr<IWICBitmapFlipRotator> rotator;
        UINT w = 0;
        UINT h = 0;
        if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) &&
            SUCCEEDED(factory->CreateDecoderFromFilename(file.c_str(), nullptr, GENERIC_READ,
                                                         WICDecodeMetadataCacheOnDemand, &decoder)) &&
            SUCCEEDED(decoder->GetFrame(0, &frame)) && SUCCEEDED(frame->GetSize(&w, &h)) && w > 0 && h > 0 &&
            (options.largestSide == 0 || std::max(w, h) <= static_cast<UINT>(options.largestSide))) {
            const CropRect crop = centreCrop(static_cast<int>(w), static_cast<int>(h), static_cast<double>(width) / height);
            const WICRect rect{crop.x, crop.y, crop.width, crop.height};
            DecodedImage image{width, height, std::vector<std::uint8_t>(static_cast<std::size_t>(width) * height * 4)};
            if (SUCCEEDED(factory->CreateBitmapClipper(&clipper)) && SUCCEEDED(clipper->Initialize(frame.Get(), &rect)) &&
                SUCCEEDED(factory->CreateBitmapScaler(&scaler)) &&
                SUCCEEDED(scaler->Initialize(clipper.Get(), static_cast<UINT>(width), static_cast<UINT>(height),
                                             WICBitmapInterpolationModeHighQualityCubic)) &&
                SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
                SUCCEEDED(converter->Initialize(scaler.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr,
                                                0.0, WICBitmapPaletteTypeCustom)) &&
                SUCCEEDED(converter->CopyPixels(nullptr, static_cast<UINT>(width) * 4, static_cast<UINT>(image.rgba.size()),
                                                image.rgba.data()))) {
                result = std::move(image);
            }
            // Turned at the end: only the small square is, not the whole photo.
            const auto turn = options.upright && width == height ? turnOf(*frame.Get()) : WICBitmapTransformRotate0;
            const UINT stride = static_cast<UINT>(width) * 4;
            if (result && turn != WICBitmapTransformRotate0 &&
                SUCCEEDED(factory->CreateBitmapFromMemory(static_cast<UINT>(width), static_cast<UINT>(height), GUID_WICPixelFormat32bppRGBA,
                                                          stride, static_cast<UINT>(result->rgba.size()), result->rgba.data(), &held)) &&
                SUCCEEDED(factory->CreateBitmapFlipRotator(&rotator)) && SUCCEEDED(rotator->Initialize(held.Get(), turn))) {
                rotator->CopyPixels(nullptr, stride, static_cast<UINT>(result->rgba.size()), result->rgba.data());
            }
        }
    } // the COM objects are released before COM is stopped
    if (mustUninit) {
        CoUninitialize();
    }
    return result;
}

bool WicCoverImages::makeCover(const std::filesystem::path& picture, const std::filesystem::path& target) {
    WicImageDecoder decoder;
    auto image = decoder.decodeCropped(picture, kWidth, kHeight);
    if (!image) {
        return false;
    }
    roundCorners(*image, kCornerRadius);
    return writeWhole(target, encodeTga(*image));
}

bool WicCoverImages::makeThumbnail(const std::filesystem::path& picture, const std::filesystem::path& target,
                                   int width, int height) {
    if (width <= 0 || height <= 0) {
        return false;
    }
    WicImageDecoder decoder;
    const auto image = decoder.decodeCropped(picture, width, height);
    return image && writeWhole(target, encodeTga(*image));
}

// WIC encoder, through a temporary file like writeWhole.
bool writeJpeg(const std::filesystem::path& file, const DecodedImage& image, float quality) {
    const HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool mustUninit = SUCCEEDED(init);
    std::filesystem::path temp = file;
    temp += L".tmp";
    bool ok = false;
    {
        // JPEG has no transparency: the pixels are given as 24-bit BGR.
        std::vector<std::uint8_t> bgr(static_cast<std::size_t>(image.width) * image.height * 3);
        for (std::size_t i = 0, o = 0; o < bgr.size(); i += 4, o += 3) {
            bgr[o] = image.rgba[i + 2];
            bgr[o + 1] = image.rgba[i + 1];
            bgr[o + 2] = image.rgba[i];
        }
        ComPtr<IWICImagingFactory> factory;
        ComPtr<IWICStream> stream;
        ComPtr<IWICBitmapEncoder> encoder;
        ComPtr<IWICBitmapFrameEncode> frame;
        ComPtr<IPropertyBag2> options;
        WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
        if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) &&
            SUCCEEDED(factory->CreateStream(&stream)) &&
            SUCCEEDED(stream->InitializeFromFilename(temp.c_str(), GENERIC_WRITE)) &&
            SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &encoder)) &&
            SUCCEEDED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)) &&
            SUCCEEDED(encoder->CreateNewFrame(&frame, &options))) {
            PROPBAG2 option{};
            option.pstrName = const_cast<LPOLESTR>(L"ImageQuality");
            VARIANT value;
            VariantInit(&value);
            value.vt = VT_R4;
            value.fltVal = quality;
            ok = SUCCEEDED(options->Write(1, &option, &value)) && SUCCEEDED(frame->Initialize(options.Get())) &&
                 SUCCEEDED(frame->SetSize(static_cast<UINT>(image.width), static_cast<UINT>(image.height))) &&
                 SUCCEEDED(frame->SetPixelFormat(&format)) && format == GUID_WICPixelFormat24bppBGR &&
                 SUCCEEDED(frame->WritePixels(static_cast<UINT>(image.height), static_cast<UINT>(image.width) * 3,
                                              static_cast<UINT>(bgr.size()), bgr.data())) &&
                 SUCCEEDED(frame->Commit()) && SUCCEEDED(encoder->Commit());
        }
    } // the stream is closed here, before the file is renamed
    if (mustUninit) {
        CoUninitialize();
    }
    std::error_code ec;
    if (ok) {
        std::filesystem::rename(temp, file, ec); // replaces the old file
    }
    if (!ok || ec) {
        std::filesystem::remove(temp, ec);
        return false;
    }
    return true;
}

bool WicCoverImages::makeBackdrop(const std::filesystem::path& picture, const std::filesystem::path& target) {
    WicImageDecoder decoder;
    auto image = decoder.decodeCropped(picture, kBackdropWidth, kBackdropHeight);
    if (!image) {
        return false;
    }
    fadeBottomToBlack(*image, kBackdropFade);
    return writeJpeg(target, *image, 0.9F);
}

bool WicCoverImages::makeBanner(const std::filesystem::path& picture, const std::filesystem::path& target) {
    WicImageDecoder decoder;
    const auto image = decoder.decodeCropped(picture, kBannerWidth, kBannerHeight);
    return image && writeWhole(target, encodeTga(*image));
}

} // namespace hurbex
