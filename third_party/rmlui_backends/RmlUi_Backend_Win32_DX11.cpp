#include "RmlUi_Backend.h"
#include "RmlUi_Include_Windows.h"
#include "RmlUi_Platform_Win32.h"
#include "RmlUi_Renderer_DX11.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Input.h>
#include <RmlUi/Core/Log.h>
#include <RmlUi/Core/Profiling.h>
#include <optional>

#ifdef RMLUI_USE_STB_IMAGE_LOADER
	#define STB_IMAGE_IMPLEMENTATION
	#include "stb_image.h"
	#include <RmlUi/Core/FileInterface.h>
#endif

/**
    Custom render interface example for the DX11/Win32 backend.

    Overloads the DX11 render interface to load textures through stb_image.
 */
class RenderInterface_DX11_Win32 : public RenderInterface_DX11 {
public:
	RenderInterface_DX11_Win32(ID3D11Device* p_d3d_device) : RenderInterface_DX11(p_d3d_device) {}

#ifdef RMLUI_USE_STB_IMAGE_LOADER
	Rml::TextureHandle LoadTexture(Rml::Vector2i& texture_dimensions, const Rml::String& source) override
	{
		int texture_width = 0, texture_height = 0, num_channels = 0;
		size_t image_size_bytes = 0;
		uint8_t* texture_data = nullptr;

		// Find where on disk the file is
		Rml::FileInterface* file_interface = Rml::GetFileInterface();
		Rml::FileHandle file_handle = file_interface->Open(source);
		if (!file_handle)
		{
			// Tell RmlUI that the image is invalid
			texture_data = nullptr;
			return false;
		}

		// Hurbex: asleep, only its size is needed (for the layout), not its pixels.
		if (!IsOpen())
		{
			const bool known = stbi_info_from_file((FILE*)file_handle, &texture_width, &texture_height, &num_channels) != 0;
			file_interface->Close(file_handle);
			texture_dimensions = {texture_width, texture_height};
			return known ? GenerateTexture({}, texture_dimensions) : Rml::TextureHandle(0);
		}

		// Load the file through stb_image
		// Hurbex: always 4 channels (RGBA). The official backend asked for the file's own count, so a
		// JPEG (3 channels, the backgrounds behind Home) was drawn as garbage.
		texture_data = stbi_load_from_file((FILE*)file_handle, &texture_width, &texture_height, &num_channels, 4);
		num_channels = 4;
		// Hurbex: the file is read whole, close it now. The official backend never closed it, so every
		// picture shown stayed open (and could not be deleted or replaced) until Hurbex closed.
		file_interface->Close(file_handle);

		// If the file data is correct
		if (texture_data != nullptr)
		{
			// Compute number of elements in texture
			image_size_bytes = texture_width * texture_height * num_channels;

			// Pre-multiply the data
			for (int i = 0; i < image_size_bytes; i += 4)
			{
				texture_data[i + 0] = (uint8_t)((texture_data[i + 0] * texture_data[i + 3]) / 255);
				texture_data[i + 1] = (uint8_t)((texture_data[i + 1] * texture_data[i + 3]) / 255);
				texture_data[i + 2] = (uint8_t)((texture_data[i + 2] * texture_data[i + 3]) / 255);
			}

			texture_dimensions.x = texture_width;
			texture_dimensions.y = texture_height;

			Rml::TextureHandle handle = GeneratePicture({texture_data, image_size_bytes}, texture_dimensions);

			stbi_image_free(texture_data);
			return handle;
		}
		return false;
	}
#endif
};

/**
High DPI support using Windows Per Monitor V2 DPI awareness.

Requires Windows 10, version 1703.
*/
#ifndef DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
	#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ((HANDLE) - 4)
#endif
#ifndef WM_DPICHANGED
	#define WM_DPICHANGED 0x02E0
#endif

// Declare pointers to the DPI aware Windows API functions.
using ProcSetProcessDpiAwarenessContext = BOOL(WINAPI*)(HANDLE value);
using ProcGetDpiForWindow = UINT(WINAPI*)(HWND hwnd);
using ProcAdjustWindowRectExForDpi = BOOL(WINAPI*)(LPRECT lpRect, DWORD dwStyle, BOOL bMenu, DWORD dwExStyle, UINT dpi);

using ProcGetThreadDpiAwarenessContext = HANDLE(WINAPI*)();
using ProcAreDpiAwarenessContextsEqual = BOOL(WINAPI*)(HANDLE a, HANDLE b);

static bool has_dpi_support = false;
static ProcSetProcessDpiAwarenessContext procSetProcessDpiAwarenessContext = NULL;
static ProcGetDpiForWindow procGetDpiForWindow = NULL;
static ProcAdjustWindowRectExForDpi procAdjustWindowRectExForDpi = NULL;

// Hurbex: its manifest (src/app/hurbex.manifest) already asks for Per Monitor V2. Windows then
// refuses to set it again ("access denied"), which is not a failure: the scale must be used.
static bool IsAlreadyPerMonitorV2()
{
	const HMODULE user32 = GetModuleHandle(TEXT("User32.dll"));
	const auto current = (ProcGetThreadDpiAwarenessContext)(void*)GetProcAddress(user32, "GetThreadDpiAwarenessContext");
	const auto equal = (ProcAreDpiAwarenessContextsEqual)(void*)GetProcAddress(user32, "AreDpiAwarenessContextsEqual");
	return current != NULL && equal != NULL && equal(current(), DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
}

// Make ourselves DPI aware on supported Windows versions.
static void InitializeDpiSupport()
{
	// Cast function pointers to void* first for MinGW not to emit errors.
	procSetProcessDpiAwarenessContext =
		(ProcSetProcessDpiAwarenessContext)(void*)GetProcAddress(GetModuleHandle(TEXT("User32.dll")), "SetProcessDpiAwarenessContext");
	procGetDpiForWindow = (ProcGetDpiForWindow)(void*)GetProcAddress(GetModuleHandle(TEXT("User32.dll")), "GetDpiForWindow");
	procAdjustWindowRectExForDpi =
		(ProcAdjustWindowRectExForDpi)(void*)GetProcAddress(GetModuleHandle(TEXT("User32.dll")), "AdjustWindowRectExForDpi");

	if (!has_dpi_support && procSetProcessDpiAwarenessContext != NULL && procGetDpiForWindow != NULL && procAdjustWindowRectExForDpi != NULL)
	{
		// Activate Per Monitor V2.
		if (procSetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) || IsAlreadyPerMonitorV2())
			has_dpi_support = true;
	}
}

static UINT GetWindowDpi(HWND window_handle)
{
	if (has_dpi_support)
	{
		UINT dpi = procGetDpiForWindow(window_handle);
		if (dpi != 0)
			return dpi;
	}
	return USER_DEFAULT_SCREEN_DPI;
}

static float GetDensityIndependentPixelRatio(HWND window_handle)
{
	return float(GetWindowDpi(window_handle)) / float(USER_DEFAULT_SCREEN_DPI);
}

// Create the window but don't show it yet. Returns the pixel size of the window, which may be different than the passed size due to DPI settings.
static HWND InitializeWindow(HINSTANCE instance_handle, const std::wstring& name, int& inout_width, int& inout_height, bool allow_resize);

struct DeviceResources {
	ID3D11Device* pd3dDevice = nullptr;
	ID3D11DeviceContext* pd3dDeviceContext = nullptr;
	IDXGISwapChain* pSwapChain = nullptr;
	bool swapchain_occluded = false;
	ID3D11RenderTargetView* pMainRenderTargetView = nullptr;
};

// D3D Creation / Cleanup functions
static bool CreateDeviceD3D(HWND hwnd, DeviceResources& device_resources);
static void CleanupDeviceD3D(DeviceResources& device_resources);
static void CreateRenderTarget(DeviceResources& device_resources);
static void CleanupRenderTarget(DeviceResources& device_resources);

/**
Global data used by this backend.

Lifetime governed by the calls to Backend::Initialize() and Backend::Shutdown().
*/
struct BackendData {
	SystemInterface_Win32 system_interface;
	std::optional<RenderInterface_DX11_Win32> render_interface;
	TextInputMethodEditor_Win32 text_input_method_editor;

	HINSTANCE instance_handle = nullptr;
	std::wstring instance_name;
	HWND window_handle = nullptr;

	DeviceResources device_resources;

	bool context_dimensions_dirty = true;
	bool buffer_dimensions_dirty = true;
	Rml::Vector2i window_dimensions;
	bool running = true;
	bool minimized = false; // Hurbex

	// Arguments set during event processing and nulled otherwise.
	Rml::Context* context = nullptr;
	KeyDownCallback key_down_callback = nullptr;

	// Hurbex: the "interface size" setting (Backend::SetInterfaceScale); empty = Windows' scale.
	std::function<float(float, float)> interface_scale;

	// Hurbex: the window covers its whole screen, without frame (Backend::SetFullScreen), and the
	// screen it covers. `full_screen_used`: the app uses both modes (not with --windowed), so the
	// Windows "maximize" button goes back to full screen.
	bool fullscreen = false;
	bool full_screen_used = false;
	HMONITOR fullscreen_monitor = nullptr;
	Rml::Vector2i windowed_size_dp = {1280, 800}; // the size of the simple window
	std::function<void(bool)> on_full_screen_changed;
};
static Rml::UniquePtr<BackendData> data;

// Hurbex: gives the window the size of the whole screen `monitor` (Backend::FillScreen). Never
// activates the window: a game in front stays in front.
static void FitToMonitor(HWND window_handle, HMONITOR monitor)
{
	MONITORINFO info = {};
	info.cbSize = sizeof(info);
	if (!monitor || !GetMonitorInfoW(monitor, &info))
		return;
	data->fullscreen_monitor = monitor; // before any move below: WM_MOVE then sees the same screen
	const RECT screen = info.rcMonitor;

	// Minimised or maximized: the size is given as the "normal" placement, the one Windows gives
	// back when the window is restored. Its coordinates are "workspace" ones: the screen's, moved
	// by the taskbar when it sits on the left or at the top.
	const bool minimised = IsIconic(window_handle) != FALSE;
	if (minimised || IsZoomed(window_handle))
	{
		WINDOWPLACEMENT placement = {};
		placement.length = sizeof(placement);
		if (GetWindowPlacement(window_handle, &placement))
		{
			placement.rcNormalPosition = screen;
			OffsetRect(&placement.rcNormalPosition, info.rcMonitor.left - info.rcWork.left, info.rcMonitor.top - info.rcWork.top);
			placement.flags &= ~static_cast<UINT>(WPF_RESTORETOMAXIMIZED); // restored = the whole screen
			placement.showCmd = minimised ? SW_SHOWMINNOACTIVE : SW_SHOWNOACTIVATE;
			SetWindowPlacement(window_handle, &placement);
		}
		if (minimised)
			return; // the window gets that size when it is shown again
	}
	SetWindowPos(window_handle, nullptr, screen.left, screen.top, screen.right - screen.left, screen.bottom - screen.top,
		SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

// Hurbex: the simple window, centered on its screen: the size given to Initialize, smaller if
// the screen is (its free area, without the taskbar).
static void PlaceWindowed(HWND window_handle)
{
	MONITORINFO info = {};
	info.cbSize = sizeof(info);
	if (!GetMonitorInfoW(MonitorFromWindow(window_handle, MONITOR_DEFAULTTONEAREST), &info))
		return;
	const RECT work = info.rcWork;
	const UINT dpi = GetWindowDpi(window_handle);
	const DWORD style = static_cast<DWORD>(GetWindowLongPtrW(window_handle, GWL_STYLE));
	const DWORD extended_style = static_cast<DWORD>(GetWindowLongPtrW(window_handle, GWL_EXSTYLE));
	RECT frame = {0, 0, data->windowed_size_dp.x * int(dpi) / USER_DEFAULT_SCREEN_DPI,
		data->windowed_size_dp.y * int(dpi) / USER_DEFAULT_SCREEN_DPI};
	if (has_dpi_support)
		procAdjustWindowRectExForDpi(&frame, style, FALSE, extended_style, dpi);
	else
		AdjustWindowRectEx(&frame, style, FALSE, extended_style);
	const int width = Rml::Math::Min(int(frame.right - frame.left), int(work.right - work.left));
	const int height = Rml::Math::Min(int(frame.bottom - frame.top), int(work.bottom - work.top));
	RECT target;
	target.left = work.left + (work.right - work.left - width) / 2;
	target.top = work.top + (work.bottom - work.top - height) / 2;
	target.right = target.left + width;
	target.bottom = target.top + height;

	// Through the "normal" placement (workspace coordinates, see FitToMonitor): right also when
	// the window is minimised or maximized.
	const bool minimised = IsIconic(window_handle) != FALSE;
	WINDOWPLACEMENT placement = {};
	placement.length = sizeof(placement);
	if (GetWindowPlacement(window_handle, &placement))
	{
		placement.rcNormalPosition = target;
		OffsetRect(&placement.rcNormalPosition, info.rcMonitor.left - info.rcWork.left, info.rcMonitor.top - info.rcWork.top);
		placement.flags &= ~static_cast<UINT>(WPF_RESTORETOMAXIMIZED);
		placement.showCmd = minimised ? SW_SHOWMINNOACTIVE : SW_SHOWNORMAL;
		SetWindowPlacement(window_handle, &placement);
	}
	if (!minimised)
		SetWindowPos(window_handle, nullptr, target.left, target.top, width, height,
			SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
}

void Backend::SetFullScreen(bool full_screen)
{
	RMLUI_ASSERT(data);
	HWND window_handle = data->window_handle;
	const bool changed = data->fullscreen != full_screen;
	data->fullscreen = full_screen;
	data->full_screen_used = true;
	// Full screen: no title bar and no border. The minimise box and the window menu stay: the
	// taskbar button still minimises the window and Alt+F4 still closes it.
	const LONG_PTR frame_parts = WS_CAPTION | WS_THICKFRAME | WS_MAXIMIZEBOX;
	const LONG_PTR style = GetWindowLongPtrW(window_handle, GWL_STYLE);
	const LONG_PTR new_style = full_screen ? (style & ~frame_parts) : (style | frame_parts);
	if (new_style != style)
		SetWindowLongPtrW(window_handle, GWL_STYLE, new_style);
	if (full_screen)
		FitToMonitor(window_handle, MonitorFromWindow(window_handle, MONITOR_DEFAULTTONEAREST));
	else if (changed || IsZoomed(window_handle))
		PlaceWindowed(window_handle);
	if (changed && data->on_full_screen_changed)
		data->on_full_screen_changed(full_screen);
}

bool Backend::IsFullScreen()
{
	RMLUI_ASSERT(data);
	return data->fullscreen;
}

void Backend::SetOnFullScreenChanged(std::function<void(bool full_screen)> changed)
{
	RMLUI_ASSERT(data);
	data->on_full_screen_changed = std::move(changed);
}

void Backend::Minimize()
{
	RMLUI_ASSERT(data);
	::ShowWindow(data->window_handle, SW_MINIMIZE);
}

void Backend::Close()
{
	RMLUI_ASSERT(data);
	::PostMessageW(data->window_handle, WM_CLOSE, 0, 0); // the same way as Alt+F4
}

// Hurbex: the dp-ratio given to RmlUi: Windows' scale, times the interface size.
static float ContextDpRatio()
{
	const float system_ratio = GetDensityIndependentPixelRatio(data->window_handle);
	if (!data->interface_scale)
		return system_ratio;
	const float width_dp = float(data->window_dimensions.x) / system_ratio;
	const float height_dp = float(data->window_dimensions.y) / system_ratio;
	return system_ratio * data->interface_scale(width_dp, height_dp);
}

static void ApplyContextDimensions(Rml::Context* context)
{
	data->context_dimensions_dirty = false;
	context->SetDimensions(data->window_dimensions);
	context->SetDensityIndependentPixelRatio(ContextDpRatio());
}

void Backend::SetInterfaceScale(Rml::Context* context, std::function<float(float width_dp, float height_dp)> scale)
{
	RMLUI_ASSERT(data);
	data->interface_scale = std::move(scale);
	data->context_dimensions_dirty = true;
	if (context)
		ApplyContextDimensions(context);
}

bool Backend::Initialize(const char* window_name, int width, int height, bool allow_resize)
{
	RMLUI_ASSERT(!data);

	const std::wstring name = RmlWin32::ConvertToUTF16(Rml::String(window_name));

	data = Rml::MakeUnique<BackendData>();
	data->instance_handle = GetModuleHandle(nullptr);
	data->instance_name = name.data();

	InitializeDpiSupport();

	// Initialize the window but don't show it yet.
	HWND window_handle = InitializeWindow(data->instance_handle, name, width, height, allow_resize);
	if (!window_handle)
		return false;

	if (!CreateDeviceD3D(window_handle, data->device_resources))
	{
		::CloseWindow(window_handle);
		return false;
	}

#ifdef RMLUI_USE_STB_IMAGE_LOADER
	// iPhone PNGs are pre-multiplied. Un-premultiply them because we handle pre-multiplication manually on decode.
	stbi_set_unpremultiply_on_load(true);
	// iPhone PNGs are encoded as BGRA, this tells stb_image to unpack as RGBA.
	stbi_convert_iphone_png_to_rgb(true);
#endif

	data->render_interface.emplace(data->device_resources.pd3dDevice);

	data->window_handle = window_handle;
	data->system_interface.SetWindow(window_handle);
	data->windowed_size_dp = {width * int(USER_DEFAULT_SCREEN_DPI) / int(GetWindowDpi(window_handle)),
		height * int(USER_DEFAULT_SCREEN_DPI) / int(GetWindowDpi(window_handle))}; // back to dp

	// Now we are ready to show the window. Hurbex: maximized, it fills the screen (the size given
	// to Initialize is the size of the window when the player restores it).
	::ShowWindow(window_handle, SW_SHOWMAXIMIZED);
	::SetForegroundWindow(window_handle);
	::SetFocus(window_handle);

	// Provide a backend-specific text input handler to manage the IME.
	Rml::SetTextInputHandler(&data->text_input_method_editor);

	return true;
}

void Backend::Shutdown()
{
	RMLUI_ASSERT(data);

	// As we forcefully override the global text input handler, we must reset it before the data is destroyed to avoid any potential use-after-free.
	if (Rml::GetTextInputHandler() == &data->text_input_method_editor)
		Rml::SetTextInputHandler(nullptr);

	// Cleanup renderer resources
	data->render_interface.reset();

	// Shutdown DirectX11
	CleanupDeviceD3D(data->device_resources);

	::DestroyWindow(data->window_handle);
	::UnregisterClassW((LPCWSTR)data->instance_name.data(), data->instance_handle);

	data.reset();
}

Rml::SystemInterface* Backend::GetSystemInterface()
{
	RMLUI_ASSERT(data);
	return &data->system_interface;
}

Rml::RenderInterface* Backend::GetRenderInterface()
{
	RMLUI_ASSERT(data);
	return &(*data->render_interface);
}

static bool NextEvent(MSG& message, UINT timeout)
{
	if (timeout != 0)
	{
		UINT_PTR timer_id = SetTimer(NULL, 0, timeout, NULL);
		BOOL res = GetMessage(&message, NULL, 0, 0);
		KillTimer(NULL, timer_id);
		if (message.message != WM_TIMER || message.hwnd != nullptr || message.wParam != timer_id)
			return res;
	}
	return PeekMessage(&message, nullptr, 0, 0, PM_REMOVE);
}

bool Backend::ProcessEvents(Rml::Context* context, KeyDownCallback key_down_callback, bool power_save)
{
	RMLUI_ASSERT(data && context);

	// The initial window size may have been affected by system DPI settings, apply the actual pixel size and dp-ratio to the context.
	if (data->context_dimensions_dirty)
		ApplyContextDimensions(context);

	data->context = context;
	data->key_down_callback = key_down_callback;

	MSG message;
	bool has_message = NextEvent(message, power_save ? static_cast<int>(Rml::Math::Min(context->GetNextUpdateDelay(), 10.0) * 1000.0) : 0);
	while (has_message)
	{
		// Dispatch the message to our local event handler below.
		TranslateMessage(&message);
		DispatchMessage(&message);

		has_message = NextEvent(message, 0);
	}

	data->context = nullptr;
	data->key_down_callback = nullptr;

	const bool result = data->running;
	data->running = true;
	return result;
}

void Backend::RequestExit()
{
	RMLUI_ASSERT(data);
	data->running = false;
}

void Backend::TrimGraphicsMemory()
{
	RMLUI_ASSERT(data);
	if (!data->device_resources.pd3dDevice)
		return; // asleep
	data->render_interface->FreeSpareGeometry();
	IDXGIDevice3* dxgi_device = nullptr;
	if (SUCCEEDED(data->device_resources.pd3dDevice->QueryInterface(IID_PPV_ARGS(&dxgi_device))))
	{
		dxgi_device->Trim();
		dxgi_device->Release();
	}
}

void Backend::CloseGraphics()
{
	RMLUI_ASSERT(data);
	if (!data->device_resources.pd3dDevice)
		return;
	Rml::ReleaseCompiledGeometry();
	Rml::ReleaseTextures();
	data->render_interface->Close();
	CleanupRenderTarget(data->device_resources);
	// Direct3D frees what was released only once the drawing orders under way are done.
	data->device_resources.pd3dDeviceContext->ClearState();
	data->device_resources.pd3dDeviceContext->Flush();
	CleanupDeviceD3D(data->device_resources);
}

bool Backend::OpenGraphics()
{
	RMLUI_ASSERT(data);
	if (data->device_resources.pd3dDevice)
		return true;
	if (!CreateDeviceD3D(data->window_handle, data->device_resources))
	{
		CleanupDeviceD3D(data->device_resources);
		return false;
	}
	data->render_interface->Open(data->device_resources.pd3dDevice);
	Rml::ReleaseTextures();              // the stand-ins given while closed
	data->buffer_dimensions_dirty = true; // the new picture of the window takes its size
	return true;
}

void Backend::BeginFrame()
{
	RMLUI_ASSERT(data);

	// Handle window resize (we don't resize directly in the WM_SIZE handler)
	if (data->buffer_dimensions_dirty)
	{
		data->buffer_dimensions_dirty = false;
		CleanupRenderTarget(data->device_resources);
		if (data->window_dimensions != Rml::Vector2i{0, 0})
		{
			data->device_resources.pSwapChain->ResizeBuffers(0, data->window_dimensions.x, data->window_dimensions.y, DXGI_FORMAT_UNKNOWN, 0);
			CreateRenderTarget(data->device_resources);
		}
	}

	if (data->window_dimensions != Rml::Vector2i{0, 0})
	{
		data->render_interface->Clear(data->device_resources.pMainRenderTargetView);
		data->render_interface->BeginFrame(data->device_resources.pMainRenderTargetView);
	}
}

void Backend::PresentFrame()
{
	RMLUI_ASSERT(data);
	data->render_interface->EndFrame(data->device_resources.pMainRenderTargetView);

	// Present with vsync enabled, set to zero to disable.
	constexpr unsigned int sync_interval = 1;

	HRESULT hr = data->device_resources.pSwapChain->Present(sync_interval, 0);
	data->device_resources.swapchain_occluded = (hr == DXGI_STATUS_OCCLUDED);

	// Optional, used to mark frames during performance profiling.
	RMLUI_FrameMark;
}

// Local event handler for window and input events.
static LRESULT CALLBACK WindowProcedureHandler(HWND window_handle, UINT message, WPARAM w_param, LPARAM l_param)
{
	RMLUI_ASSERT(data);

	// Hurbex: the full screen window follows its screen: another resolution (a game changed it)
	// or another screen (Windows + Shift + arrow). Then the message goes on as usual.
	if (data->fullscreen && (message == WM_DISPLAYCHANGE || message == WM_MOVE))
	{
		const HMONITOR monitor = MonitorFromWindow(window_handle, MONITOR_DEFAULTTONEAREST);
		if (message == WM_DISPLAYCHANGE || (monitor != data->fullscreen_monitor && !IsIconic(window_handle)))
			FitToMonitor(window_handle, monitor);
	}

	switch (message)
	{
	case WM_NCACTIVATE:
	case WM_NCPAINT:
		// Handle Windows Aero Snap
		return DefWindowProcW(window_handle, message, w_param, l_param);
	case WM_CLOSE:
	{
		data->running = false;
		return 0;
	}
	break;
	case WM_SYSCOMMAND:
		// Hurbex: in the simple window, "maximize" (its button, a double click on the title bar)
		// goes back to full screen.
		if ((w_param & 0xFFF0) == SC_MAXIMIZE && data->full_screen_used && !data->fullscreen)
		{
			Backend::SetFullScreen(true);
			return 0;
		}
		break;
	case WM_GETMINMAXINFO:
	{
		// Hurbex: full screen, the window is the screen's size, even on a small screen (the
		// interface size then shrinks the interface to fit).
		if (data->fullscreen)
			break;
		// Hurbex: the window cannot get smaller than the screens are made for (the toolbar
		// and the game sheet need about 1180 x 700 dp), whatever the screen scale.
		const float ratio = GetDensityIndependentPixelRatio(window_handle);
		MINMAXINFO* info = reinterpret_cast<MINMAXINFO*>(l_param);
		info->ptMinTrackSize.x = static_cast<LONG>(1180.f * ratio);
		info->ptMinTrackSize.y = static_cast<LONG>(700.f * ratio);
		// Never more than the screen has: with a big Windows scale the interface shrinks instead.
		MONITORINFO monitor = {};
		monitor.cbSize = sizeof(monitor);
		if (GetMonitorInfoW(MonitorFromWindow(window_handle, MONITOR_DEFAULTTONEAREST), &monitor))
		{
			info->ptMinTrackSize.x = Rml::Math::Min(info->ptMinTrackSize.x, monitor.rcWork.right - monitor.rcWork.left);
			info->ptMinTrackSize.y = Rml::Math::Min(info->ptMinTrackSize.y, monitor.rcWork.bottom - monitor.rcWork.top);
		}
		return 0;
	}
	case WM_SIZE:
	{
		// Hurbex: minimized, the page keeps its layout (made for nothing at 1 x 1, then again when
		// shown). At the same size nothing else would tell the main loop: a message does, both ways.
		if (data->minimized != (w_param == SIZE_MINIMIZED))
		{
			data->minimized = !data->minimized;
			PostMessageW(window_handle, WM_NULL, 0, 0);
		}
		if (data->minimized)
			return 0;
		const int width = LOWORD(l_param);
		const int height = HIWORD(l_param);
		data->window_dimensions = Rml::Math::Max(Rml::Vector2i{1, 1}, {width, height});
		data->context_dimensions_dirty = true;
		data->buffer_dimensions_dirty = true;
		if (data->render_interface)
			data->render_interface->SetViewport(data->window_dimensions.x, data->window_dimensions.y);
		if (data->context)
			ApplyContextDimensions(data->context); // Hurbex: the interface size depends on the window size
		return 0;
	}
	break;
	case WM_DPICHANGED:
	{
		RECT* new_pos = (RECT*)l_param;
		if (data->fullscreen) // Hurbex: the whole screen, not the size Windows suggests
			FitToMonitor(window_handle, MonitorFromRect(new_pos, MONITOR_DEFAULTTONEAREST));
		else
			SetWindowPos(window_handle, NULL, new_pos->left, new_pos->top, new_pos->right - new_pos->left, new_pos->bottom - new_pos->top,
				SWP_NOZORDER | SWP_NOACTIVATE);
		if (data->context && has_dpi_support)
			ApplyContextDimensions(data->context); // Hurbex: with the interface size
		return 0;
	}
	break;
	case WM_KEYDOWN:
	{
		// Override the default key event callback to add global shortcuts for the samples.
		Rml::Context* context = data->context;
		KeyDownCallback key_down_callback = data->key_down_callback;

		const Rml::Input::KeyIdentifier rml_key = RmlWin32::ConvertKey((int)w_param);
		const int rml_modifier = RmlWin32::GetKeyModifierState();
		const float native_dp_ratio = GetDensityIndependentPixelRatio(window_handle);

		// See if we have any global shortcuts that take priority over the context.
		if (key_down_callback && !key_down_callback(context, rml_key, rml_modifier, native_dp_ratio, true))
			return 0;
		// Otherwise, hand the event over to the context by calling the input handler as normal.
		if (!RmlWin32::WindowProcedure(context, data->text_input_method_editor, window_handle, message, w_param, l_param))
			return 0;
		// The key was not consumed by the context either, try keyboard shortcuts of lower priority.
		if (key_down_callback && !key_down_callback(context, rml_key, rml_modifier, native_dp_ratio, false))
			return 0;
		return 0;
	}
	break;
	default:
	{
		// Submit it to the platform handler for default input handling.
		if (!RmlWin32::WindowProcedure(data->context, data->text_input_method_editor, window_handle, message, w_param, l_param))
			return 0;
	}
	break;
	}

	// All unhandled messages go to DefWindowProc.
	return DefWindowProc(window_handle, message, w_param, l_param);
}

static HWND InitializeWindow(HINSTANCE instance_handle, const std::wstring& name, int& inout_width, int& inout_height, bool allow_resize)
{
	// Fill out the window class struct.
	WNDCLASSW window_class;
	ZeroMemory(&window_class, sizeof(window_class));
	window_class.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
	window_class.lpfnWndProc = &WindowProcedureHandler; // Attach our local event handler.
	window_class.cbClsExtra = 0;
	window_class.cbWndExtra = 0;
	window_class.hInstance = instance_handle;
	// Hurbex: its own icon (resource 1 of hurbex.exe, src/app/hurbex.rc.in); Windows' one if missing.
	window_class.hIcon = LoadIcon(instance_handle, MAKEINTRESOURCE(1));
	if (!window_class.hIcon)
		window_class.hIcon = LoadIcon(nullptr, IDI_WINLOGO);
	window_class.hCursor = LoadCursor(nullptr, IDC_ARROW);
	// Hurbex: black until the first frame is drawn (the default left a white window for a moment).
	window_class.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
	window_class.lpszMenuName = nullptr;
	window_class.lpszClassName = name.data();

	if (!RegisterClassW(&window_class))
	{
		Rml::Log::Message(Rml::Log::LT_ERROR, "Failed to register window class");
		return nullptr;
	}

	HWND window_handle = CreateWindowExW(WS_EX_APPWINDOW | WS_EX_WINDOWEDGE,
		name.data(),                                                                // Window class name.
		name.data(), WS_CLIPSIBLINGS | WS_CLIPCHILDREN | WS_OVERLAPPEDWINDOW, 0, 0, // Window position.
		0, 0,                                                                       // Window size.
		nullptr, nullptr, instance_handle, nullptr);

	if (!window_handle)
	{
		Rml::Log::Message(Rml::Log::LT_ERROR, "Failed to create window");
		return nullptr;
	}

	UINT window_dpi = GetWindowDpi(window_handle);
	inout_width = (inout_width * (int)window_dpi) / USER_DEFAULT_SCREEN_DPI;
	inout_height = (inout_height * (int)window_dpi) / USER_DEFAULT_SCREEN_DPI;

	DWORD style = (allow_resize ? WS_OVERLAPPEDWINDOW : (WS_OVERLAPPEDWINDOW & ~WS_SIZEBOX & ~WS_MAXIMIZEBOX));
	DWORD extended_style = WS_EX_APPWINDOW | WS_EX_WINDOWEDGE;

	// Adjust the window size to take the edges into account.
	RECT window_rect;
	window_rect.top = 0;
	window_rect.left = 0;
	window_rect.right = inout_width;
	window_rect.bottom = inout_height;
	if (has_dpi_support)
		procAdjustWindowRectExForDpi(&window_rect, style, FALSE, extended_style, window_dpi);
	else
		AdjustWindowRectEx(&window_rect, style, FALSE, extended_style);

	SetWindowLong(window_handle, GWL_EXSTYLE, extended_style);
	SetWindowLong(window_handle, GWL_STYLE, style);

	// Resize the window and center it on the screen.
	Rml::Vector2i screen_size = {GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
	Rml::Vector2i window_size = {int(window_rect.right - window_rect.left), int(window_rect.bottom - window_rect.top)};
	Rml::Vector2i window_pos = Rml::Math::Max((screen_size - window_size) / 2, Rml::Vector2i(0));

	SetWindowPos(window_handle, HWND_TOP, window_pos.x, window_pos.y, window_size.x, window_size.y, SWP_NOACTIVATE);

	return window_handle;
}

static bool CreateDeviceD3D(HWND hwnd, DeviceResources& device_resources)
{
	// Setup swap chain
	DXGI_SWAP_CHAIN_DESC sd;
	ZeroMemory(&sd, sizeof(sd));
	sd.BufferCount = 2;
	sd.BufferDesc.Width = 0;
	sd.BufferDesc.Height = 0;
	sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	sd.BufferDesc.RefreshRate.Numerator = 60;
	sd.BufferDesc.RefreshRate.Denominator = 1;
	sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
	sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	sd.OutputWindow = hwnd;
	sd.SampleDesc.Count = 1;
	sd.SampleDesc.Quality = 0;
	sd.Windowed = TRUE;
	sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

	UINT createDeviceFlags = 0;
#ifdef RMLUI_DX_DEBUG
	// Enable debug layer
	createDeviceFlags |= D3D11_CREATE_DEVICE_DEBUG;
#endif
	D3D_FEATURE_LEVEL featureLevel;
	const D3D_FEATURE_LEVEL featureLevelArray[2] = {
		D3D_FEATURE_LEVEL_11_0,
		D3D_FEATURE_LEVEL_10_0,
	};
	HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags, featureLevelArray, 2,
		D3D11_SDK_VERSION, &sd, &device_resources.pSwapChain, &device_resources.pd3dDevice, &featureLevel, &device_resources.pd3dDeviceContext);
	if (res == DXGI_ERROR_UNSUPPORTED) // Try high-performance WARP software driver if hardware is not available.
		res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd,
			&device_resources.pSwapChain, &device_resources.pd3dDevice, &featureLevel, &device_resources.pd3dDeviceContext);
	if (res != S_OK)
		return false;

	CreateRenderTarget(data->device_resources);
	return true;
}

static void CleanupDeviceD3D(DeviceResources& device_resources)
{
	CleanupRenderTarget(device_resources);
	if (device_resources.pSwapChain)
	{
		device_resources.pSwapChain->Release();
		device_resources.pSwapChain = nullptr;
	}
	if (device_resources.pd3dDeviceContext)
	{
		device_resources.pd3dDeviceContext->Release();
		device_resources.pd3dDeviceContext = nullptr;
	}
	if (device_resources.pd3dDevice)
	{
		device_resources.pd3dDevice->Release();
		device_resources.pd3dDevice = nullptr;
	}
}

static void CreateRenderTarget(DeviceResources& device_resources)
{
	ID3D11Texture2D* pBackBuffer = nullptr;
	device_resources.pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
	device_resources.pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &device_resources.pMainRenderTargetView);
	pBackBuffer->Release();
}

static void CleanupRenderTarget(DeviceResources& device_resources)
{
	if (device_resources.pMainRenderTargetView)
	{
		device_resources.pMainRenderTargetView->Release();
		device_resources.pMainRenderTargetView = nullptr;
	}
}
