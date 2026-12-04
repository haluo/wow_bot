#include "calibrate/canvas.hpp"
#include "calibrate/controls.h"
#include "capture.hpp"
#include <commctrl.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <cstring>
#include <cwchar>
#include <stdexcept>
#include <utility>

namespace {
using namespace wow;
using namespace wow::calibrate;

std::wstring wide(const char* message) {
    int n = MultiByteToWideChar(CP_UTF8, 0, message, -1, nullptr, 0);
    if (!n) return L"操作失败";
    std::wstring text(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, message, -1, text.data(), n);
    text.resize(n - 1);
    return text;
}

std::wstring absolute_path(const std::wstring& path) {
    const DWORD required = GetFullPathNameW(path.c_str(), 0, nullptr, nullptr);
    std::wstring result(required, L'\0');
    const DWORD count = GetFullPathNameW(path.c_str(), required, result.data(), nullptr);
    if (!required || !count || count >= required) throw std::runtime_error("无法解析样本路径");
    result.resize(count);
    return result;
}

std::optional<std::wstring> file_dialog(HWND owner, const wchar_t* title, bool save = false, bool exe = false) {
    std::wstring path(32768, L'\0');
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner;
    dialog.lpstrTitle = title;
    dialog.lpstrFilter = exe ? L"场景程序 (*.exe)\0*.exe\0" : L"32 位 BMP 样本 (*.bmp)\0*.bmp\0";
    dialog.lpstrFile = path.data();
    dialog.nMaxFile = static_cast<DWORD>(path.size());
    dialog.lpstrDefExt = exe ? L"exe" : L"bmp";
    dialog.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST |
                   (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (!(save ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog))) {
        if (CommDlgExtendedError()) throw std::runtime_error("无法打开文件选择窗口");
        return {};
    }
    path.resize(std::wcslen(path.c_str()));
    return path;
}

void clipboard(HWND owner, const std::wstring& text) {
    const auto bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    void* buffer = memory ? GlobalLock(memory) : nullptr;
    if (!buffer) {
        if (memory) GlobalFree(memory);
        throw std::runtime_error("无法分配剪贴板文本");
    }
    std::memcpy(buffer, text.c_str(), bytes);
    GlobalUnlock(memory);
    if (OpenClipboard(owner)) {
        if (EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, memory)) memory = nullptr;
        CloseClipboard();
    }
    if (memory) {
        GlobalFree(memory);
        throw std::runtime_error("剪贴板暂时不可用，请重试");
    }
}

struct Dialog {
    HWND window{};
    Canvas canvas;
    std::optional<Calibration> data;
    std::wstring initial_path, colors_exe, mining_exe;

    void enable(int id, bool value) const { EnableWindow(GetDlgItem(window, id), value); }
    void label(int id, const std::wstring& text) const { SetDlgItemTextW(window, id, text.c_str()); }
    LRESULT item(int id, UINT msg, WPARAM w = 0, LPARAM l = 0) const {
        return SendDlgItemMessageW(window, id, msg, w, l);
    }

    void refresh(int selected = -1) {
        const bool comparing = data && data->comparison.has_value();
        enable(ID_COMPARE, data.has_value());
        enable(ID_BACK, comparing);
        enable(ID_FIT, data.has_value());
        enable(ID_TOLERANCE, data && !data->points.empty());
        enable(ID_COLORS_CMD, data && !data->points.empty());
        enable(ID_MINING_CMD, data && data->box.has_value());
        item(ID_POINTS, LB_RESETCONTENT);
        if (data && !data->points.empty()) {
            const auto result = match_points(data->preview().frame, data->points);
            auto miss = result.mismatches.begin();
            for (const auto& p : data->points) {
                const wchar_t* status = L"命中";
                if (miss != result.mismatches.end() && miss->rule.x == p.x && miss->rule.y == p.y) {
                    status = miss->actual ? L"未命中" : L"越界";
                    ++miss;
                }
                wchar_t row[100]{};
                std::swprintf(row, 100, L"(%d, %d)   %d, %d, %d   %ls", p.x, p.y,
                              p.expected.red, p.expected.green, p.expected.blue, status);
                item(ID_POINTS, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(row));
            }
            if (selected < 0 || selected >= static_cast<int>(data->points.size()))
                selected = static_cast<int>(data->points.size()) - 1;
            item(ID_POINTS, LB_SETCURSEL, selected);
        }
        enable(ID_REMOVE, item(ID_POINTS, LB_GETCURSEL) != LB_ERR);
        label(ID_TOL_VALUE, std::to_wstring(item(ID_TOLERANCE, TBM_GETPOS)));
        std::wstring box = L"尚未框选";
        if (data && data->box) {
            const auto& r = *data->box;
            box = L"(" + std::to_wstring(r.x) + L", " + std::to_wstring(r.y) + L")    " +
                  std::to_wstring(r.width) + L" × " + std::to_wstring(r.height);
        }
        label(ID_BOX, box);
        label(ID_HINT, comparing ? L"正在验证采样点，返回样本可继续取色" : L"单击取色，拖动框选有纹理的模板");
        canvas.repaint();
    }

    void show_image() {
        canvas.display(data ? &*data : nullptr, IsDlgButtonChecked(window, ID_FIT) == BST_CHECKED);
        label(ID_PIXEL, L"");
        if (data) {
            const auto& image = data->preview();
            label(ID_SOURCE, (data->comparison ? std::wstring(L"验证帧  ") : std::wstring(L"样本  ")) +
                  std::to_wstring(image.frame.width()) + L" × " + std::to_wstring(image.frame.height()) +
                  L"    " + image.path);
        }
        refresh();
    }

    void open_sample(Image image) {
        data = Calibration{std::move(image)};
        data->set_tolerance(static_cast<int>(item(ID_TOLERANCE, TBM_GETPOS)));
        show_image();
    }

    void capture() {
        const HWND edit = GetDlgItem(window, ID_TITLE);
        std::wstring title(GetWindowTextLengthW(edit) + 1, L'\0');
        title.resize(GetWindowTextW(edit, title.data(), static_cast<int>(title.size())));
        if (title.empty()) throw std::invalid_argument("请填写要截图的完整窗口标题");
        // 桌面截图前让标定窗口退出合成画面，避免把自身盖在样本上。
        ShowWindow(window, SW_HIDE);
        std::optional<Frame> frame;
        try {
            DwmFlush();
            frame = capture_client(title);
        } catch (...) {
            ShowWindow(window, SW_SHOW);
            throw;
        }
        ShowWindow(window, SW_SHOW);
        const auto path = file_dialog(window, L"保存窗口截图作为标定样本", true);
        if (path) {
            save_bmp(*frame, *path);
            open_sample({std::move(*frame), *path});
        }
    }

    void copy_command(bool mining) {
        const wchar_t* name = mining ? L"wow_mining.exe" : L"wow_colors.exe";
        auto& exe = mining ? mining_exe : colors_exe;
        if (exe.empty()) {
            std::wstring module(32768, L'\0');
            const DWORD n = GetModuleFileNameW(nullptr, module.data(), static_cast<DWORD>(module.size()));
            if (!n || n >= module.size()) throw std::runtime_error("无法定位程序目录");
            module.resize(n);
            exe = module.substr(0, module.find_last_of(L"\\/") + 1) + name;
        }
        const DWORD attributes = GetFileAttributesW(exe.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY)) {
            const auto title = std::wstring(L"选择已构建的 ") + name;
            const auto path = file_dialog(window, title.c_str(), false, true);
            if (!path) return;
            exe = *path;
        }
        clipboard(window, mining ? data->mining_command(exe) : data->colors_command(exe));
        label(ID_HINT, L"已复制，可粘贴到 PowerShell 回放");
    }

    bool command(int id, int notify) {
        switch (id) {
        case ID_OPEN:
        case ID_COMPARE:
            if (const auto path = file_dialog(window, id == ID_OPEN ? L"打开标定样本" : L"打开用于验证的画面")) {
                Image image{load_bmp(*path), *path};
                if (id == ID_OPEN) open_sample(std::move(image));
                else {
                    data->comparison = std::move(image);
                    show_image();
                }
            }
            break;
        case ID_CAPTURE: capture(); break;
        case ID_BACK: data->comparison.reset(); show_image(); break;
        case ID_FIT: show_image(); break;
        case ID_CANVAS: refresh(); break;
        case ID_REMOVE: {
            const auto i = item(ID_POINTS, LB_GETCURSEL);
            if (i != LB_ERR) data->points.erase(data->points.begin() + i);
            refresh(static_cast<int>(i));
            break;
        }
        case ID_POINTS:
            if (notify == LBN_SELCHANGE) enable(ID_REMOVE, item(ID_POINTS, LB_GETCURSEL) != LB_ERR);
            break;
        case ID_COLORS_CMD: copy_command(false); break;
        case ID_MINING_CMD: copy_command(true); break;
        case IDCANCEL: EndDialog(window, 0); break;
        default: return false;
        }
        return true;
    }
};

INT_PTR CALLBACK dialog_proc(HWND window, UINT msg, WPARAM w, LPARAM l) {
    auto* self = reinterpret_cast<Dialog*>(GetWindowLongPtrW(window, DWLP_USER));
    try {
        if (msg == WM_INITDIALOG) {
            self = reinterpret_cast<Dialog*>(l);
            self->window = window;
            SetWindowLongPtrW(window, DWLP_USER, l);
            self->canvas.attach(GetDlgItem(window, ID_CANVAS));
            CheckDlgButton(window, ID_FIT, BST_CHECKED);
            self->item(ID_TOLERANCE, TBM_SETRANGE, TRUE, MAKELPARAM(0, 255));
            self->show_image();
            if (!self->initial_path.empty())
                self->open_sample({load_bmp(self->initial_path), self->initial_path});
            return TRUE;
        }
        if (!self) return FALSE;
        if (msg == WM_COMMAND) return self->command(LOWORD(w), HIWORD(w));
        if (msg == WM_HSCROLL && reinterpret_cast<HWND>(l) == GetDlgItem(window, ID_TOLERANCE) && self->data) {
            self->data->set_tolerance(static_cast<int>(self->item(ID_TOLERANCE, TBM_GETPOS)));
            self->refresh(static_cast<int>(self->item(ID_POINTS, LB_GETCURSEL)));
            return TRUE;
        }
        if (msg == WM_CLOSE) { EndDialog(window, 0); return TRUE; }
    } catch (const std::exception& error) {
        MessageBoxW(window, wide(error.what()).c_str(), L"图色标定", MB_ICONERROR);
        return TRUE;
    }
    return FALSE;
}
} // 匿名命名空间

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    try {
        INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_BAR_CLASSES};
        if (!InitCommonControlsEx(&controls) || !Canvas::register_class(instance))
            throw std::runtime_error("无法初始化标定窗口");
        Dialog dialog;
        int count = 0;
        auto args = CommandLineToArgvW(GetCommandLineW(), &count);
        if (!args) throw std::runtime_error("无法读取启动参数");
        const std::wstring path = count == 2 ? args[1] : L"";
        LocalFree(args);
        if (count > 2) throw std::invalid_argument("用法：wow_calibrate.exe [样本.bmp]");
        if (!path.empty()) dialog.initial_path = absolute_path(path);
        if (DialogBoxParamW(instance, MAKEINTRESOURCEW(ID_CALIBRATE), nullptr, dialog_proc,
                            reinterpret_cast<LPARAM>(&dialog)) == -1)
            throw std::runtime_error("无法创建标定窗口");
        return 0;
    } catch (const std::exception& error) {
        MessageBoxW(nullptr, wide(error.what()).c_str(), L"图色标定", MB_ICONERROR);
        return 1;
    }
}
