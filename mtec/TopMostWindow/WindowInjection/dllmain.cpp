// Mainly from [MobileShell](https://github.com/ADeltaX/MobileShell)

#include "pch.h"

#include <algorithm>
#include <cstdarg>
#include <string>
#include <tchar.h>
#include <memory>
#include <type_traits>
#include <vector>

#include "./img.h"
#include "./bitmap_loader.h"

#pragma comment(lib, "gdi32.lib")


enum ZBID
{
	ZBID_DEFAULT = 0,
	ZBID_DESKTOP = 1,
	ZBID_UIACCESS = 2,
	ZBID_IMMERSIVE_IHM = 3,
	ZBID_IMMERSIVE_NOTIFICATION = 4,
	ZBID_IMMERSIVE_APPCHROME = 5,
	ZBID_IMMERSIVE_MOGO = 6,
	ZBID_IMMERSIVE_EDGY = 7,
	ZBID_IMMERSIVE_INACTIVEMOBODY = 8,
	ZBID_IMMERSIVE_INACTIVEDOCK = 9,
	ZBID_IMMERSIVE_ACTIVEMOBODY = 10,
	ZBID_IMMERSIVE_ACTIVEDOCK = 11,
	ZBID_IMMERSIVE_BACKGROUND = 12,
	ZBID_IMMERSIVE_SEARCH = 13,
	ZBID_GENUINE_WINDOWS = 14,
	ZBID_IMMERSIVE_RESTRICTED = 15,
	ZBID_SYSTEM_TOOLS = 16,
	ZBID_LOCK = 17,
	ZBID_ABOVELOCK_UX = 18,
};

#define  __imp_SetBrokeredForeground 2522

const TCHAR* WindowTitle = _T("RustDeskPrivacyWindow");
const TCHAR* ClassName = _T("RustDeskPrivacyWindowClass");
const TCHAR* DefaultBmpPath = _T("C:\\aa.bmp");
constexpr LONG PRIVACY_BITMAP_WIDTH = 1920;
constexpr LONG PRIVACY_BITMAP_HEIGHT = 1080;
constexpr UINT WM_RUSTDESK_REFRESH_WINDOWS = WM_APP + 1;
constexpr UINT WM_RUSTDESK_SHUTDOWN_WINDOWS = WM_APP + 2;
constexpr UINT WM_RUSTDESK_SHOW_WINDOWS = WM_APP + 3;
constexpr UINT WM_RUSTDESK_HIDE_WINDOWS = WM_APP + 4;

typedef enum tagDWMWINDOWATTRIBUTE {
	DWMWA_NCRENDERING_ENABLED = 1,
	DWMWA_NCRENDERING_POLICY,
	DWMWA_TRANSITIONS_FORCEDISABLED,
	DWMWA_ALLOW_NCPAINT,
	DWMWA_CAPTION_BUTTON_BOUNDS,
	DWMWA_NONCLIENT_RTL_LAYOUT,
	DWMWA_FORCE_ICONIC_REPRESENTATION,
	DWMWA_FLIP3D_POLICY,
	DWMWA_EXTENDED_FRAME_BOUNDS,
	DWMWA_HAS_ICONIC_BITMAP,
	DWMWA_DISALLOW_PEEK,
	DWMWA_EXCLUDED_FROM_PEEK,
	DWMWA_CLOAK,
	DWMWA_CLOAKED,
	DWMWA_FREEZE_REPRESENTATION,
	DWMWA_PASSIVE_UPDATE_MODE,
	DWMWA_USE_HOSTBACKDROPBRUSH,
	DWMWA_USE_IMMERSIVE_DARK_MODE = 20,
	DWMWA_WINDOW_CORNER_PREFERENCE = 33,
	DWMWA_BORDER_COLOR,
	DWMWA_CAPTION_COLOR,
	DWMWA_TEXT_COLOR,
	DWMWA_VISIBLE_FRAME_BORDER_THICKNESS,
	DWMWA_SYSTEMBACKDROP_TYPE,
	DWMWA_LAST,
} DWMWINDOWATTRIBUTE;

typedef HWND(WINAPI* CreateWindowInBand)(_In_ DWORD dwExStyle, _In_opt_ ATOM atom, _In_opt_ LPCWSTR lpWindowName, _In_ DWORD dwStyle, _In_ int X, _In_ int Y, _In_ int nWidth, _In_ int nHeight, _In_opt_ HWND hWndParent, _In_opt_ HMENU hMenu, _In_opt_ HINSTANCE hInstance, _In_opt_ LPVOID lpParam, DWORD band);
typedef BOOL(WINAPI* SetWindowBand)(HWND hWnd, HWND hwndInsertAfter, DWORD dwBand);
typedef BOOL(WINAPI* GetWindowBand)(HWND hWnd, PDWORD pdwBand);
typedef HDWP(WINAPI* DeferWindowPosAndBand)(_In_ HDWP hWinPosInfo, _In_ HWND hWnd, _In_opt_ HWND hWndInsertAfter, _In_ int x, _In_ int y, _In_ int cx, _In_ int cy, _In_ UINT uFlags, DWORD band, DWORD pls);
typedef HRESULT(WINAPI* DwmSetWindowAttributeFunc)(HWND hwnd, DWMWINDOWATTRIBUTE dwAttribute, LPCVOID pvAttribute, DWORD cbAttribute);

typedef BOOL(WINAPI* SetBrokeredForeground)(HWND hWnd);

// Window handles are owned by the privacy window thread. DllMain must not read
// g_hwnds; it signals the thread with PostThreadMessage instead.
std::vector<HWND> g_hwnds;
ATOM g_privacy_window_atom = 0;
HMODULE g_module = nullptr;
UINT g_zbid = ZBID_DEFAULT;
volatile LONG g_window_thread_id = 0;
// These window-state flags are read and written only on the privacy window thread.
bool g_refresh_pending = false;
bool g_refreshing_windows = false;
bool g_shutting_down_windows = false;
bool g_show_windows_after_refresh = false;
bool g_privacy_windows_visible = false;

// TODO: Read the register table to get the path.
// Or use hard code bitmap data.
TCHAR g_bmpPath[256] = { 0, };

bool g_loadFromMemory = true;

#ifdef WINDOWINJECTION_EXPORTS
BitmapLoader g_bitmapLoader(false);
#else
BitmapLoader g_bitmapLoader(true);
#endif

// Mainly from https://github.com/microsoft/Windows-classic-samples/blob/67a8cddc25880ebc64018e833f0bf51589fd4521/Samples/Win7Samples/winui/shell/appshellintegration/NotificationIcon/NotificationIcon.cpp#L360
VOID OnPaintGdi(HWND hwnd, HDC hdc);

// https://faithlife.codes/blog/2008/09/displaying_a_splash_screen_with_c_part_i/
// https://stackoverflow.com/a/66238748/1926020
VOID OnPaintGdiPlus(HWND hwnd, HDC hdc);

BOOL IsWindowsVersionOrGreater(
	DWORD os_major,
	DWORD os_minor,
	DWORD build_number,
	WORD service_pack_major,
	WORD service_pack_minor);
HRESULT SetDwmBoolWindowAttribute(HWND hwnd, DWMWINDOWATTRIBUTE attribute, BOOL enabled);
HWND CreateWin(HMODULE hModule, UINT zbid, const TCHAR* title, const TCHAR* classname, const RECT& monitorRect);
bool CreatePrivacyWindows(HMODULE hModule, UINT zbid, bool showWindows);
bool RefreshPrivacyWindows(HMODULE hModule, UINT zbid);
void SchedulePrivacyWindowRefresh();
bool HandlePrivacyThreadMessage(UINT message);
bool PostPrivacyThreadMessage(UINT message, bool reportError);
DWORD GetPrivacyWindowThreadId();
bool RemovePrivacyWindow(HWND hwnd);
bool DestroyPrivacyWindowsFrom(size_t begin);
HWND FailCreatedWindow(HWND hwnd, const TCHAR* caption);
void SetPrivacyWindowsVisible(bool visible);
void DebugLogLastError(const TCHAR* caption);
DWORD FinishPrivacyThread(DWORD result);
static void OverlayLog(const wchar_t* format, ...);
static void PaintOverlay(HWND hwnd);
static void ShowPrivacyWindow(HWND hwnd);

LRESULT CALLBACK TrashParentWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message)
	{
	case WM_CREATE:
		break;

	case WM_DESTROY:
		if (!g_refreshing_windows && !g_shutting_down_windows)
		{
			if (FALSE != IsWindowVisible(hwnd))
			{
				g_show_windows_after_refresh = true;
			}
			if (RemovePrivacyWindow(hwnd))
			{
				SchedulePrivacyWindowRefresh();
			}
		}
		break;
	case WM_DISPLAYCHANGE:
	case WM_SETTINGCHANGE:
		SchedulePrivacyWindowRefresh();
		break;
	case WM_RUSTDESK_REFRESH_WINDOWS:
	case WM_RUSTDESK_SHOW_WINDOWS:
	case WM_RUSTDESK_HIDE_WINDOWS:
		(void)HandlePrivacyThreadMessage(message);
		break;

	case WM_WINDOWPOSCHANGING:
		return 0;
	case WM_CLOSE:
		HANDLE myself;
		myself = OpenProcess(PROCESS_ALL_ACCESS, false, GetCurrentProcessId());
		TerminateProcess(myself, 0);
		return true;

	case WM_PAINT:
		{
			// paint a pretty picture
			PAINTSTRUCT ps;
			HDC hdc = BeginPaint(hwnd, &ps);
			if (hdc)
			{
				// OnPaintGdi(hwnd, hdc);
				OnPaintGdiPlus(hwnd, hdc);
				EndPaint(hwnd, &ps);
			}
		}
		break;

	default:
		break;
	}

	return DefWindowProc(hwnd, message, wParam, lParam);
}

void ShowErrorMsg(const TCHAR* caption)
{
	DWORD code = GetLastError();
	TCHAR msg[256] = { 0, };
	FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
		NULL, code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
		msg, (sizeof(msg) / sizeof(msg[0])), NULL);
	OverlayLog(L"erro em %s, codigo 0x%x", caption, code);

#ifdef WINDOWINJECTION_EXPORTS
	TCHAR buf[1024] = { 0, };
	_sntprintf_s(buf, sizeof(buf) / sizeof(buf[0]), _TRUNCATE, _T("%s: %s, code 0x%x\n"), caption, msg, code);
	OutputDebugString(buf);
#else
	_tprintf(_T("%s: %s, code 0x%x\n"), caption, msg, code);
#endif
}

void ShowBitmapLoaderErrorMsg(const TCHAR* msg, EBitmapLoader code, const TCHAR* detail)
{
#ifdef WINDOWINJECTION_EXPORTS
	TCHAR buf[1024] = { 0, };
	_sntprintf_s(
		buf,
		sizeof(buf) / sizeof(buf[0]),
		_TRUNCATE,
		_T("%s, %s, code %d"),
		msg,
		detail,
		static_cast<int>(code));
	OutputDebugString(buf);
#else
	_tprintf(_T("BitmapLoader: %s, %s, code %d\n"), msg, detail, static_cast<int>(code));
#endif
}

// ---------------------------------------------------------------------------------------------
// GestaoTI Remote: tela "Em manutencao".
// O programa grava, ao lado desta DLL, o arquivo mtec_overlay.txt (UTF-8):
//   linha 1 = texto mostrado; linha 2 = nome do arquivo do logo (PNG, na mesma pasta);
//   linha 3 = opacidade do preto, de 0 a 255 (padrao 128, ou 50%).
// Sao duas janelas por monitor, as duas do tipo que o Windows e a lupa (captura no Windows
// antigo) conseguem esconder de quem acessa: a de fundo, preta com transparencia uniforme, e
// sobre ela a do logo e texto, com o restante vazado por cor-chave. Nao usar
// UpdateLayeredWindow (transparencia por pixel): antes do Windows 11 essa janela aparecia
// tambem para quem estava acessando.
// ---------------------------------------------------------------------------------------------
// cor que fica vazada na janela do logo e texto (quase preta: a borda suavizada vira contorno)
static const COLORREF OVERLAY_KEY_COLOR = RGB(1, 2, 3);
static const TCHAR* OverlayContentClassName = _T("GestaoTIOverlayContentClass");

static std::wstring OverlayDir()
{
	wchar_t path[MAX_PATH] = { 0, };
	DWORD n = GetModuleFileNameW(g_module, path, MAX_PATH);
	if (n == 0 || n >= MAX_PATH)
	{
		return L"";
	}
	std::wstring dir(path, n);
	size_t pos = dir.find_last_of(L"\\/");
	if (pos == std::wstring::npos)
	{
		return L"";
	}
	return dir.substr(0, pos + 1);
}

static std::wstring Utf8ToWide(const std::string& s)
{
	if (s.empty())
	{
		return L"";
	}
	int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
	if (n <= 0)
	{
		return L"";
	}
	std::wstring w(static_cast<size_t>(n), L'\0');
	MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &w[0], n);
	return w;
}

static void ReadOverlayConfig(std::wstring& text, std::wstring& logoPath, BYTE& alpha)
{
	alpha = 128;
	text = L"Em manuten\u00e7\u00e3o";
	logoPath.clear();

	const std::wstring dir = OverlayDir();
	if (dir.empty())
	{
		return;
	}
	HANDLE h = CreateFileW((dir + L"mtec_overlay.txt").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (h == INVALID_HANDLE_VALUE)
	{
		return;
	}
	char buf[2048] = { 0, };
	DWORD got = 0;
	BOOL ok = ReadFile(h, buf, sizeof(buf) - 1, &got, nullptr);
	CloseHandle(h);
	if (FALSE == ok || got == 0)
	{
		return;
	}

	DWORD start = 0;
	if (got >= 3 && static_cast<unsigned char>(buf[0]) == 0xEF && static_cast<unsigned char>(buf[1]) == 0xBB && static_cast<unsigned char>(buf[2]) == 0xBF)
	{
		start = 3;
	}
	std::string lines[3];
	int idx = 0;
	for (DWORD i = start; i < got && idx < 3; ++i)
	{
		const char c = buf[i];
		if (c == '\n')
		{
			++idx;
			continue;
		}
		if (c == '\r')
		{
			continue;
		}
		lines[idx].push_back(c);
	}

	const std::wstring t = Utf8ToWide(lines[0]);
	if (!t.empty())
	{
		text = t;
	}
	const std::wstring name = Utf8ToWide(lines[1]);
	// minimo de 25 (cerca de 10%): com zero a janela deixaria de receber o mouse
	if (!lines[2].empty() && lines[2].size() <= 3 && lines[2].find_first_not_of("0123456789") == std::string::npos)
	{
		int value = 0;
		for (const char d : lines[2])
		{
			value = value * 10 + (d - '0');
		}
		alpha = static_cast<BYTE>(value < 25 ? 25 : (value > 255 ? 255 : value));
	}
	// so o nome do arquivo, na pasta da DLL
	if (!name.empty() && name.find_first_of(L"\\/:") == std::wstring::npos)
	{
		logoPath = dir + name;
	}
}

static void DrawOverlayContent(HDC target, int w, int h)
{
	std::wstring text;
	std::wstring logoPath;
	BYTE alpha = 128;
	ReadOverlayConfig(text, logoPath, alpha);

	HDC hdcMem = CreateCompatibleDC(target);
	if (!hdcMem)
	{
		return;
	}
	HBITMAP hbm = CreateCompatibleBitmap(target, w, h);
	if (!hbm)
	{
		DeleteDC(hdcMem);
		return;
	}
	HGDIOBJ oldBmp = SelectObject(hdcMem, hbm);
	const RECT all = { 0, 0, w, h };
	HBRUSH key = CreateSolidBrush(OVERLAY_KEY_COLOR);
	FillRect(hdcMem, &all, key);
	DeleteObject(key);
	{
		Gdiplus::Graphics g(hdcMem);
		g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
		g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
		g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);

		const Gdiplus::REAL fw = static_cast<Gdiplus::REAL>(w);
		const Gdiplus::REAL fh = static_cast<Gdiplus::REAL>(h);

		Gdiplus::REAL fontPx = fh / 16.0f;
		if (fontPx < 24.0f)
		{
			fontPx = 24.0f;
		}
		Gdiplus::FontFamily segoe(L"Segoe UI");
		const Gdiplus::FontFamily* family = (segoe.GetLastStatus() == Gdiplus::Ok) ? &segoe : Gdiplus::FontFamily::GenericSansSerif();
		Gdiplus::Font font(family, fontPx, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
		Gdiplus::StringFormat fmt;
		fmt.SetAlignment(Gdiplus::StringAlignmentCenter);

		Gdiplus::RectF layout(fw * 0.05f, 0.0f, fw * 0.9f, fh);
		Gdiplus::RectF box;
		g.MeasureString(text.c_str(), -1, &font, layout, &fmt, &box);

		// logo (opcional)
		Gdiplus::REAL logoW = 0.0f;
		Gdiplus::REAL logoH = 0.0f;
		std::unique_ptr<Gdiplus::Bitmap> logo;
		if (!logoPath.empty())
		{
			logo.reset(new Gdiplus::Bitmap(logoPath.c_str()));
			if (logo->GetLastStatus() == Gdiplus::Ok && logo->GetWidth() > 0 && logo->GetHeight() > 0)
			{
				const Gdiplus::REAL lw = static_cast<Gdiplus::REAL>(logo->GetWidth());
				const Gdiplus::REAL lh = static_cast<Gdiplus::REAL>(logo->GetHeight());
				Gdiplus::REAL ratio = (fw * 0.35f) / lw;
				const Gdiplus::REAL ratioH = (fh * 0.20f) / lh;
				if (ratioH < ratio)
				{
					ratio = ratioH;
				}
				if (ratio > 2.5f)
				{
					ratio = 2.5f;
				}
				logoW = lw * ratio;
				logoH = lh * ratio;
			}
			else
			{
				logo.reset();
			}
		}

		const Gdiplus::REAL gap = logo ? fontPx * 0.6f : 0.0f;
		const Gdiplus::REAL totalH = logoH + gap + box.Height;
		Gdiplus::REAL y = (fh - totalH) / 2.0f;
		if (y < 0.0f)
		{
			y = 0.0f;
		}
		if (logo)
		{
			g.DrawImage(logo.get(), Gdiplus::RectF((fw - logoW) / 2.0f, y, logoW, logoH));
		}
		const Gdiplus::REAL ty = y + logoH + gap;
		Gdiplus::SolidBrush shadow(Gdiplus::Color(170, 0, 0, 0));
		Gdiplus::SolidBrush white(Gdiplus::Color(255, 255, 255, 255));
		g.DrawString(text.c_str(), -1, &font, Gdiplus::RectF(layout.X + 2.0f, ty + 2.0f, layout.Width, box.Height + fontPx), &fmt, &shadow);
		g.DrawString(text.c_str(), -1, &font, Gdiplus::RectF(layout.X, ty, layout.Width, box.Height + fontPx), &fmt, &white);
		g.Flush(Gdiplus::FlushIntentionSync);
	}
	BitBlt(target, 0, 0, w, h, hdcMem, 0, 0, SRCCOPY);
	SelectObject(hdcMem, oldBmp);
	DeleteObject(hbm);
	DeleteDC(hdcMem);
}

static LRESULT CALLBACK OverlayContentWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message)
	{
	case WM_ERASEBKGND:
		return 1;
	case WM_CLOSE:
		return 0;
	case WM_PAINT:
		{
			PAINTSTRUCT ps;
			HDC hdc = BeginPaint(hwnd, &ps);
			if (hdc)
			{
				RECT rc;
				if (FALSE != GetClientRect(hwnd, &rc) && rc.right > 0 && rc.bottom > 0)
				{
					DrawOverlayContent(hdc, rc.right, rc.bottom);
				}
				EndPaint(hwnd, &ps);
			}
		}
		return 0;
	default:
		break;
	}
	return DefWindowProc(hwnd, message, wParam, lParam);
}

// A janela do logo e texto de cada janela de fundo fica guardada nela.
static HWND OverlayContentOf(HWND hwnd)
{
	HWND content = reinterpret_cast<HWND>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
	return (content && FALSE != IsWindow(content)) ? content : nullptr;
}

// GestaoTI Remote: registro para diagnostico, em C:\Users\Public\Documents\gestaoti_overlay.log
// (recomecado a cada vez que a DLL e carregada)
static void OverlayLogOpen(DWORD disposition, const char* line, DWORD len)
{
	wchar_t base[MAX_PATH] = { 0, };
	DWORD n = GetEnvironmentVariableW(L"PUBLIC", base, MAX_PATH);
	if (n == 0 || n >= MAX_PATH)
	{
		return;
	}
	const std::wstring path = std::wstring(base, n) + L"\\Documents\\gestaoti_overlay.log";
	HANDLE h = CreateFileW(path.c_str(), disposition == CREATE_ALWAYS ? GENERIC_WRITE : FILE_APPEND_DATA,
		FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, disposition, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (h == INVALID_HANDLE_VALUE)
	{
		return;
	}
	if (len > 0)
	{
		DWORD written = 0;
		(void)WriteFile(h, line, len, &written, nullptr);
	}
	CloseHandle(h);
}

static void OverlayLog(const wchar_t* format, ...)
{
	const DWORD lastError = GetLastError();
	wchar_t text[512] = { 0, };
	va_list args;
	va_start(args, format);
	_vsnwprintf_s(text, _countof(text), _TRUNCATE, format, args);
	va_end(args);

	SYSTEMTIME t;
	GetLocalTime(&t);
	wchar_t line[600] = { 0, };
	_snwprintf_s(line, _countof(line), _TRUNCATE, L"%04u-%02u-%02u %02u:%02u:%02u.%03u %s\r\n",
		t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, text);

	char utf8[1800] = { 0, };
	const int len = WideCharToMultiByte(CP_UTF8, 0, line, -1, utf8, sizeof(utf8), nullptr, nullptr);
	if (len > 1)
	{
		OverlayLogOpen(OPEN_ALWAYS, utf8, static_cast<DWORD>(len - 1));
	}
	SetLastError(lastError);
}

// Aplica a transparencia escolhida ao fundo e redesenha o logo e o texto.
static void PaintOverlay(HWND hwnd)
{
	std::wstring text;
	std::wstring logoPath;
	BYTE alpha = 128;
	ReadOverlayConfig(text, logoPath, alpha);
	if (FALSE == SetLayeredWindowAttributes(hwnd, 0, alpha, LWA_ALPHA))
	{
		OverlayLog(L"SetLayeredWindowAttributes falhou, codigo %lu", GetLastError());
	}
	InvalidateRect(hwnd, nullptr, TRUE);
	UpdateWindow(hwnd);

	const HWND content = OverlayContentOf(hwnd);
	if (content)
	{
		InvalidateRect(content, nullptr, TRUE);
		UpdateWindow(content);
	}
	OverlayLog(L"desenho feito, opacidade %u, aviso=%d", static_cast<unsigned int>(alpha), content ? 1 : 0);
}

// A janela aparece antes do desenho: o programa espera pouco tempo por ela, e o primeiro
// desenho (fontes e logo) pode demorar em computadores lentos.
static void ShowPrivacyWindow(HWND hwnd)
{
	ShowWindow(hwnd, SW_SHOW);
	const HWND content = OverlayContentOf(hwnd);
	if (content)
	{
		ShowWindow(content, SW_SHOWNA);
	}
	OverlayLog(L"janela mostrada, visivel=%d", IsWindowVisible(hwnd) ? 1 : 0);
	PaintOverlay(hwnd);
}

// Esconde da captura (Windows 10 2004 em diante; antes disso quem esconde e a lupa).
static void ProtectFromCapture(HWND hwnd)
{
	if (IsWindowsVersionOrGreater(10, 0, 19041, 0, 0) != TRUE)
	{
		return;
	}
	if (FALSE == SetWindowDisplayAffinity(hwnd, WDA_EXCLUDEFROMCAPTURE))
	{
		OverlayLog(L"SetWindowDisplayAffinity falhou, codigo %lu", GetLastError());
	}
	else
	{
		OverlayLog(L"janela escondida da captura");
	}
}

// Janela do logo e do texto, pertencente a janela de fundo: fica sempre acima dela e e destruida
// junto. Tem o mesmo titulo (para a lupa tambem a esconder) e outra classe (o programa so conta e
// comanda as janelas de fundo). Se falhar, a tela fica so escurecida.
static void CreateContentWindow(CreateWindowInBand createInBand, HWND owner, HINSTANCE hInstance, const TCHAR* title, UINT zbid, const RECT& monitorRect)
{
	static ATOM atom = 0;
	if (atom == 0)
	{
		WNDCLASSEX wc = {};
		wc.cbSize = sizeof(WNDCLASSEX);
		wc.style = CS_HREDRAW | CS_VREDRAW;
		wc.lpfnWndProc = OverlayContentWndProc;
		wc.hInstance = hInstance;
		wc.hCursor = LoadCursor(0, IDC_ARROW);
		wc.lpszClassName = OverlayContentClassName;
		atom = RegisterClassEx(&wc);
		if (atom == 0)
		{
			OverlayLog(L"RegisterClassEx do aviso falhou, codigo %lu", GetLastError());
			return;
		}
	}

	HWND content = createInBand(
		WS_EX_TOPMOST | WS_EX_NOACTIVATE,
		atom,
		NULL,
		0x80000000,
		0, 0, 0, 0,
		owner,
		NULL,
		hInstance,
		LPVOID(atom),
		zbid);
	if (!content)
	{
		OverlayLog(L"janela do aviso nao criada, codigo %lu", GetLastError());
		return;
	}

	if (FALSE == SetWindowText(content, title)
		|| 0 == SetWindowPos(content, nullptr, monitorRect.left, monitorRect.top,
			monitorRect.right - monitorRect.left, monitorRect.bottom - monitorRect.top, SWP_NOZORDER | SWP_NOACTIVATE)
		|| 0 == SetWindowLong(content, GWL_EXSTYLE,
			GetWindowLong(content, GWL_EXSTYLE) | WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE)
		|| FALSE == SetLayeredWindowAttributes(content, OVERLAY_KEY_COLOR, 0, LWA_COLORKEY))
	{
		OverlayLog(L"janela do aviso descartada, codigo %lu", GetLastError());
		DestroyWindow(content);
		return;
	}
	(void)SetDwmBoolWindowAttribute(content, DWMWA_EXCLUDED_FROM_PEEK, TRUE);
	ProtectFromCapture(content);
	SetWindowLongPtr(owner, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(content));
}

HWND CreateWin(HMODULE hModule, UINT zbid, const TCHAR* title, const TCHAR* classname, const RECT& monitorRect)
{
	HINSTANCE hInstance = hModule;
	WNDCLASSEX wndParentClass;

	wndParentClass.cbSize = sizeof(WNDCLASSEX);
	wndParentClass.cbClsExtra = 0;
	wndParentClass.cbWndExtra = 0;
	wndParentClass.hIcon = NULL;
	wndParentClass.lpszMenuName = NULL;
	wndParentClass.hIconSm = NULL;
	wndParentClass.lpfnWndProc = TrashParentWndProc;
	wndParentClass.hInstance = hInstance;
	wndParentClass.style = CS_HREDRAW | CS_VREDRAW;
	wndParentClass.hCursor = LoadCursor(0, IDC_ARROW);
	wndParentClass.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
	wndParentClass.lpszClassName = classname;

	auto class_atom = g_privacy_window_atom;
	if (class_atom == 0)
	{
		class_atom = RegisterClassEx(&wndParentClass);
		if (class_atom == 0)
		{
			ShowErrorMsg(_T("RegisterClassEx"));
			return nullptr;
		}
		g_privacy_window_atom = class_atom;
	}

	const auto hpath = GetModuleHandle(_T("user32.dll"));
	if (hpath == 0)
	{
		ShowErrorMsg(_T("GetModuleHandle user32.dll"));
		return nullptr;
	}

	const auto pCreateWindowInBand = CreateWindowInBand(GetProcAddress(hpath, "CreateWindowInBand"));
	if (!pCreateWindowInBand)
	{
		ShowErrorMsg(_T("GetProcAddress CreateWindowInBand"));
		return nullptr;
	}

	HWND hwnd = pCreateWindowInBand(
		WS_EX_TOPMOST | WS_EX_NOACTIVATE,
		class_atom,
		NULL,
		0x80000000,
		0, 0, 0, 0,
		NULL,
		NULL,
		wndParentClass.hInstance,
		LPVOID(class_atom),
		zbid);
	if (!hwnd)
	{
		ShowErrorMsg(_T("CreateWindowInBand"));
		return nullptr;
	}

	if (FALSE == SetWindowText(hwnd, title))
	{
		return FailCreatedWindow(hwnd, _T("SetWindowText"));
	}

	//HRGN hrg = CreateRoundRectRgn(
	//	mi.rcMonitor.left,
	//	mi.rcMonitor.top,
	//	mi.rcMonitor.right - mi.rcMonitor.left,
	//	mi.rcMonitor.bottom - mi.rcMonitor.top,
	//	8,
	//	8);
	//if (NULL == hrg)
	//{
	//	ShowErrorMsg(_T("CreateRoundRectRgn"));
	//	return nullptr;
	//}

	//if (0 == SetWindowRgn(hwnd, hrg, true))
	//{
	//	ShowErrorMsg(_T("SetWindowRgn"));
	//	return nullptr;
	//}

	//const auto pSetBrokeredForeground = SetBrokeredForeground(GetProcAddress(hpath, MAKEINTRESOURCEA(__imp_SetBrokeredForeground)));
	//pSetBrokeredForeground(hwnd); //Works only if the window is created in ZBID_GENUINE_WINDOWS band.
	//
	//const auto pSetWindowBand = SetWindowBand(GetProcAddress(hpath, "SetWindowBand"));
	//pSetWindowBand(hwnd, HWND_TOPMOST, ZBID_ABOVELOCK_UX); //This still doesn't in any case.

	if (0 == SetWindowPos(
		hwnd,
		nullptr,
		monitorRect.left,
		monitorRect.top,
		monitorRect.right - monitorRect.left,
		monitorRect.bottom - monitorRect.top,
		SWP_NOZORDER | SWP_NOACTIVATE))
	{
		return FailCreatedWindow(hwnd, _T("SetWindowPos"));
	}

	auto setLongRes = SetWindowLong(
		hwnd,
		GWL_EXSTYLE,
		GetWindowLong(hwnd, GWL_EXSTYLE) | WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE);
	if (0 == setLongRes)
	{
		return FailCreatedWindow(hwnd, _T("SetWindowLong"));
	}

	// GestaoTI Remote: transparencia uniforme ja na criacao (o valor escolhido e aplicado ao mostrar).
	if (FALSE == SetLayeredWindowAttributes(hwnd, 0, 128, LWA_ALPHA))
	{
		return FailCreatedWindow(hwnd, _T("SetLayeredWindowAttributes"));
	}

	// Keep the privacy overlay visible when taskbar Peek previews another window.
	// Do not use DWMWA_CLOAK here because it hides the privacy window itself.
	if (FAILED(SetDwmBoolWindowAttribute(hwnd, DWMWA_EXCLUDED_FROM_PEEK, TRUE)))
	{
		return FailCreatedWindow(hwnd, _T("SetDwmBoolWindowAttribute DWMWA_EXCLUDED_FROM_PEEK"));
	}

	ProtectFromCapture(hwnd);

	if (FALSE == UpdateWindow(hwnd))
	{
		return FailCreatedWindow(hwnd, _T("UpdateWindow"));
	}

	CreateContentWindow(pCreateWindowInBand, hwnd, hInstance, title, zbid, monitorRect);

	return hwnd;
}

HRESULT SetDwmBoolWindowAttribute(HWND hwnd, DWMWINDOWATTRIBUTE attribute, BOOL enabled) {
	HRESULT result;
	bool loadedDwmapi = false;
	HMODULE hMod = GetModuleHandle(TEXT("dwmapi.dll"));
	if (!hMod) {
		hMod = LoadLibrary(TEXT("dwmapi.dll"));
		loadedDwmapi = hMod != nullptr;
	}
	if (hMod) {
		DwmSetWindowAttributeFunc pDwmSetWindowAttribute = (DwmSetWindowAttributeFunc)GetProcAddress(hMod, "DwmSetWindowAttribute");
		if (pDwmSetWindowAttribute) {
			result = pDwmSetWindowAttribute(hwnd, attribute, &enabled, sizeof(enabled));
			if (FAILED(result)) {
				SetLastError(HRESULT_CODE(result));
			}
		}
		else {
			result = HRESULT_FROM_WIN32(GetLastError());
		}
		if (loadedDwmapi) {
			FreeLibrary(hMod);
		}
	}
	else {
		result = HRESULT_FROM_WIN32(GetLastError());
	}
	return result;
}

void DebugLogLastError(const TCHAR* caption)
{
	DWORD code = GetLastError();
	TCHAR msg[512] = { 0, };
	_sntprintf_s(msg, sizeof(msg) / sizeof(msg[0]), _TRUNCATE, _T("%s, code 0x%x\n"), caption, code);
	OutputDebugString(msg);
}

BOOL CALLBACK EnumMonitorRectProc(HMONITOR hmon, HDC, LPRECT, LPARAM lParam)
{
	auto rects = reinterpret_cast<std::vector<RECT> *>(lParam);
	MONITORINFO mi = { sizeof(mi) };
	if (0 == GetMonitorInfo(hmon, &mi))
	{
		DebugLogLastError(_T("GetMonitorInfo"));
		return FALSE;
	}
	rects->push_back(mi.rcMonitor);
	return TRUE;
}

bool GetMonitorRects(std::vector<RECT>& rects)
{
	rects.clear();
	return FALSE != EnumDisplayMonitors(nullptr, nullptr, EnumMonitorRectProc, reinterpret_cast<LPARAM>(&rects));
}

DWORD GetPrivacyWindowThreadId()
{
	return static_cast<DWORD>(InterlockedCompareExchange(&g_window_thread_id, 0, 0));
}

bool PostPrivacyThreadMessage(UINT message, bool reportError)
{
	const auto threadId = GetPrivacyWindowThreadId();
	if (threadId == 0)
	{
		return false;
	}
	if (FALSE == PostThreadMessage(threadId, message, NULL, NULL))
	{
		if (reportError)
		{
			ShowErrorMsg(_T("PostThreadMessage"));
		}
		return false;
	}
	return true;
}

void SchedulePrivacyWindowRefresh()
{
	if (g_refresh_pending)
	{
		return;
	}
	g_refresh_pending = true;
	if (!PostPrivacyThreadMessage(WM_RUSTDESK_REFRESH_WINDOWS, true))
	{
		g_refresh_pending = false;
	}
}

bool RemovePrivacyWindow(HWND hwnd)
{
	const auto it = std::find(g_hwnds.begin(), g_hwnds.end(), hwnd);
	if (it == g_hwnds.end())
	{
		return false;
	}
	g_hwnds.erase(it);
	return true;
}

bool IsAnyPrivacyWindowVisible()
{
	for (auto hwnd : g_hwnds)
	{
		if (FALSE != IsWindowVisible(hwnd))
		{
			return true;
		}
	}
	return false;
}

void SetPrivacyWindowsVisible(bool visible)
{
	g_privacy_windows_visible = visible;
	if (!visible)
	{
		g_show_windows_after_refresh = false;
	}
	for (auto hwnd : g_hwnds)
	{
		if (visible)
		{
			ShowPrivacyWindow(hwnd);
		}
		else
		{
			ShowWindow(hwnd, SW_HIDE);
			const HWND content = OverlayContentOf(hwnd);
			if (content)
			{
				ShowWindow(content, SW_HIDE);
			}
		}
	}
}

bool ResizePrivacyWindow(HWND hwnd, const RECT& monitorRect)
{
	if (0 == SetWindowPos(
		hwnd,
		nullptr,
		monitorRect.left,
		monitorRect.top,
		monitorRect.right - monitorRect.left,
		monitorRect.bottom - monitorRect.top,
		SWP_NOZORDER | SWP_NOACTIVATE))
	{
		ShowErrorMsg(_T("SetWindowPos"));
		return false;
	}
	const HWND content = OverlayContentOf(hwnd);
	if (content)
	{
		SetWindowPos(content, nullptr, monitorRect.left, monitorRect.top,
			monitorRect.right - monitorRect.left, monitorRect.bottom - monitorRect.top, SWP_NOZORDER | SWP_NOACTIVATE);
	}
	if (FALSE != IsWindowVisible(hwnd))
	{
		PaintOverlay(hwnd);
	}
	InvalidateRect(hwnd, nullptr, TRUE);
	return true;
}

bool DestroyPrivacyWindowsFrom(size_t begin)
{
	g_refreshing_windows = true;
	bool ok = true;
	std::vector<HWND> remaining(g_hwnds.begin(), g_hwnds.begin() + begin);
	for (size_t i = begin; i < g_hwnds.size(); ++i)
	{
		const auto hwnd = g_hwnds[i];
		if (FALSE == DestroyWindow(hwnd))
		{
			ShowErrorMsg(_T("DestroyWindow"));
			ok = false;
			if (FALSE != IsWindow(hwnd))
			{
				remaining.push_back(hwnd);
			}
		}
	}
	g_refreshing_windows = false;
	g_hwnds.swap(remaining);
	return ok;
}

HWND FailCreatedWindow(HWND hwnd, const TCHAR* caption)
{
	ShowErrorMsg(caption);
	if (hwnd)
	{
		const auto wasRefreshing = g_refreshing_windows;
		g_refreshing_windows = true;
		DestroyWindow(hwnd);
		g_refreshing_windows = wasRefreshing;
	}
	return nullptr;
}

bool CreatePrivacyWindows(HMODULE hModule, UINT zbid, bool showWindows)
{
	std::vector<RECT> monitorRects;
	if (!GetMonitorRects(monitorRects))
	{
		ShowErrorMsg(_T("EnumDisplayMonitors"));
		return false;
	}
	if (monitorRects.empty())
	{
		return false;
	}

	const auto createdBegin = g_hwnds.size();
	for (const auto& monitorRect : monitorRects)
	{
		auto hwnd = CreateWin(hModule, zbid, WindowTitle, ClassName, monitorRect);
		if (!hwnd)
		{
			(void)DestroyPrivacyWindowsFrom(createdBegin);
			return false;
		}
		if (showWindows)
		{
			ShowPrivacyWindow(hwnd);
		}
		g_hwnds.push_back(hwnd);
	}
	return true;
}

bool RefreshPrivacyWindows(HMODULE hModule, UINT zbid)
{
	if (g_shutting_down_windows)
	{
		return true;
	}

	std::vector<RECT> monitorRects;
	if (!GetMonitorRects(monitorRects))
	{
		ShowErrorMsg(_T("EnumDisplayMonitors"));
		return false;
	}
	if (monitorRects.empty())
	{
		return false;
	}

	const bool showWindows = g_show_windows_after_refresh || g_privacy_windows_visible || IsAnyPrivacyWindowVisible();
	const auto createdBegin = g_hwnds.size();
	for (size_t i = 0; i < monitorRects.size(); ++i)
	{
		if (i < g_hwnds.size())
		{
			if (!ResizePrivacyWindow(g_hwnds[i], monitorRects[i]))
			{
				return false;
			}
			continue;
		}

		auto hwnd = CreateWin(hModule, zbid, WindowTitle, ClassName, monitorRects[i]);
		if (!hwnd)
		{
			(void)DestroyPrivacyWindowsFrom(createdBegin);
			return false;
		}
		if (showWindows)
		{
			ShowPrivacyWindow(hwnd);
		}
		g_hwnds.push_back(hwnd);
	}

	if (g_hwnds.size() > monitorRects.size())
	{
		const bool ok = DestroyPrivacyWindowsFrom(monitorRects.size());
		if (ok)
		{
			g_show_windows_after_refresh = false;
		}
		return ok;
	}
	g_show_windows_after_refresh = false;
	return true;
}

bool HandlePrivacyThreadMessage(UINT message)
{
	switch (message)
	{
	case WM_RUSTDESK_REFRESH_WINDOWS:
		g_refresh_pending = false;
		(void)RefreshPrivacyWindows(g_module, g_zbid);
		return true;
	case WM_RUSTDESK_SHOW_WINDOWS:
		OverlayLog(L"pedido para mostrar");
		SetPrivacyWindowsVisible(true);
		return true;
	case WM_RUSTDESK_HIDE_WINDOWS:
		SetPrivacyWindowsVisible(false);
		return true;
	case WM_RUSTDESK_SHUTDOWN_WINDOWS:
		g_shutting_down_windows = true;
		(void)DestroyPrivacyWindowsFrom(0);
		PostQuitMessage(0);
		return true;
	default:
		return false;
	}
}

DWORD FinishPrivacyThread(DWORD result)
{
	InterlockedExchange(&g_window_thread_id, 0);
	return result;
}

DWORD WINAPI UwU(LPVOID lpParam)
{
	g_module = reinterpret_cast<HMODULE>(lpParam);

	OverlayLogOpen(CREATE_ALWAYS, "", 0);
	OverlayLog(L"DLL carregada");

	MSG msg;
	PeekMessage(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);
	InterlockedExchange(&g_window_thread_id, GetCurrentThreadId());

#ifdef WINDOWINJECTION_EXPORTS
	auto initRes = g_bitmapLoader.Initialize(true);
#else
	auto initRes = g_bitmapLoader.Initialize(true);
#endif
	if (EBitmapLoader::kOk != initRes)
	{
		ShowBitmapLoaderErrorMsg(_T("Initialize"), initRes, g_bitmapLoader.GetLastErrMsg());
		return FinishPrivacyThread(0);
	}

	long rect[4] = { 0, 0, PRIVACY_BITMAP_WIDTH, PRIVACY_BITMAP_HEIGHT };
	auto DIBres = EBitmapLoader::kErrUnknown;
	if (g_loadFromMemory)
	{
		DIBres = g_bitmapLoader.CreateDIBFromMemory(
			(char*)(g_img),
			static_cast<unsigned int>(g_imgLen),
			rect);
	}
	else
	{
		DIBres = g_bitmapLoader.CreateDIBFromFile(DefaultBmpPath, rect);
	}
	if (EBitmapLoader::kOk != DIBres)
	{
		ShowBitmapLoaderErrorMsg(_T("CreateDIBFromFile"), DIBres, g_bitmapLoader.GetLastErrMsg());
		return FinishPrivacyThread(0);
	}

#ifdef WINDOWINJECTION_EXPORTS
	g_zbid = ZBID_ABOVELOCK_UX;
#else
	g_zbid = ZBID_DESKTOP;
#endif

	if (!CreatePrivacyWindows(g_module, g_zbid, false))
	{
		OverlayLog(L"nenhuma janela criada");
		return FinishPrivacyThread(0);
	}
	OverlayLog(L"janelas criadas: %u", static_cast<unsigned int>(g_hwnds.size()));

#ifndef WINDOWINJECTION_EXPORTS
	for (auto hwnd : g_hwnds)
	{
		ShowWindow(hwnd, SW_SHOW);
	}
#endif

	while (GetMessage(&msg, nullptr, 0, 0))
	{
		if (HandlePrivacyThreadMessage(msg.message))
		{
			continue;
		}
		TranslateMessage(&msg);
		DispatchMessage(&msg);
	}

	return FinishPrivacyThread(0);
}

void OnPaintGdi(HWND hwnd, HDC hdc)
{
	if (!hdc)
	{
		return;
	}

	static HBITMAP hbmp = NULL;
	if (hbmp == NULL)
	{
		// hbmp = (HBITMAP)LoadImage(hInstance, MAKEINTRESOURCE(103), IMAGE_BITMAP, 0, 0, 0);

		// Resouce cannot be loaded in a DLL with different location.
		// https://stackoverflow.com/a/2197447/1926020
		const TCHAR* bmpPath = _tcslen(g_bmpPath) > 0 ? g_bmpPath: DefaultBmpPath;
		hbmp = (HBITMAP)LoadImageW(NULL, bmpPath, IMAGE_BITMAP, 0, 0, LR_DEFAULTSIZE | LR_LOADFROMFILE);

		// DeleteObject(hbmp)
	}
	if (hbmp == NULL)
	{
		// ShowErrorMsg(_T("LoadImage"));
		return;
	}

	RECT rcClient;
	if (FALSE == GetClientRect(hwnd, &rcClient))
	{
		// ShowErrorMsg(_T("GetClientRect"));
		return;
	}

	HDC hdcMem = CreateCompatibleDC(hdc);
	if (!hdcMem)
	{
		// ShowErrorMsg(_T("CreateCompatibleDC"));
		return;
	}

	HGDIOBJ hBmpOld = SelectObject(hdcMem, hbmp);
	if (FALSE == BitBlt(hdc, 0, 0, rcClient.right, rcClient.bottom, hdcMem, 0, 0, SRCCOPY))
	{
		// ShowErrorMsg(_T("SelectObject"));
		DeleteDC(hdcMem);
		return;
	}
	SelectObject(hdcMem, hBmpOld);
	DeleteDC(hdcMem);
}

VOID OnPaintGdiPlus(HWND hwnd, HDC hdc)
{
	(void)hwnd;
	if (!hdc)
	{
		return;
	}

	// janela de fundo: so preto; a opacidade vem de SetLayeredWindowAttributes
	Gdiplus::Graphics graphics(hdc);
	graphics.Clear(Gdiplus::Color::Black);
}

#ifdef WINDOWINJECTION_EXPORTS

// https://docs.microsoft.com/en-us/windows/win32/dlls/dllmain
BOOL APIENTRY DllMain(HMODULE hModule, DWORD  ulReasonForCall, LPVOID lpReserved)
{
	// https://tbhaxor.com/loading-dlls-using-cpp-in-windows/
	switch (ulReasonForCall)
	{
	case DLL_PROCESS_ATTACH:
		// Initialize once for each new process.
		{
			HANDLE thread = CreateThread(nullptr, 0, UwU, hModule, NULL, NULL);
			if (thread)
			{
				CloseHandle(thread);
			}
			else
			{
				DebugLogLastError(_T("CreateThread"));
			}
		}
		break;
	case DLL_THREAD_ATTACH:
		// Do thread-specific initialization.
		break;
	case DLL_THREAD_DETACH:
		// Do thread-specific cleanup.
		break;
	case DLL_PROCESS_DETACH:
		// Perform any necessary cleanup.
		if (lpReserved == nullptr)
		{
			// Dynamic FreeLibrary unload is unsupported and best-effort only.
			// RustDesk tears this broker down by terminating the host process,
			// and waiting for the privacy thread here would run under the loader lock.
			(void)PostPrivacyThreadMessage(WM_RUSTDESK_SHUTDOWN_WINDOWS, false);
		}
		break;
	default:
		break;
	}

	return TRUE;
}

#else

int main(int argc, char* argv[])
{
	HMODULE hInstance = GetModuleHandle(nullptr);
	if (!hInstance)
	{
		printf("Failed to GetModuleHandle, 0x%x\n", GetLastError());
		return 0;
	}

	return UwU(hInstance);
}

#endif

// https://github.com/nodejs/node-convergence-archive/blob/e11fe0c2777561827cdb7207d46b0917ef3c42a7/deps/uv/src/win/util.c#L780
BOOL IsWindowsVersionOrGreater(
	DWORD os_major,
	DWORD os_minor,
	DWORD build_number,
	WORD service_pack_major,
	WORD service_pack_minor)
{
	OSVERSIONINFOEX osvi;
	DWORDLONG condition_mask = 0;
	int op = VER_GREATER_EQUAL;

	/* Initialize the OSVERSIONINFOEX structure. */
	ZeroMemory(&osvi, sizeof(OSVERSIONINFOEX));
	osvi.dwOSVersionInfoSize = sizeof(OSVERSIONINFOEX);
	osvi.dwMajorVersion = os_major;
	osvi.dwMinorVersion = os_minor;
	osvi.dwBuildNumber = build_number;
	osvi.wServicePackMajor = service_pack_major;
	osvi.wServicePackMinor = service_pack_minor;

	/* Initialize the condition mask. */
	VER_SET_CONDITION(condition_mask, VER_MAJORVERSION, op);
	VER_SET_CONDITION(condition_mask, VER_MINORVERSION, op);
	VER_SET_CONDITION(condition_mask, VER_SERVICEPACKMAJOR, op);
	VER_SET_CONDITION(condition_mask, VER_SERVICEPACKMINOR, op);

	/* Perform the test. */
	return VerifyVersionInfo(
		&osvi,
		VER_MAJORVERSION | VER_MINORVERSION |
		VER_SERVICEPACKMAJOR | VER_SERVICEPACKMINOR,
		condition_mask);
}
