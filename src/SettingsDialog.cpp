#include "SettingsDialog.h"
#include "resource.h"

#include <commdlg.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <algorithm>

#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "Ole32.lib")

namespace
{
    struct DialogData
    {
        std::vector<std::wstring>* folders;
    };

    bool PickFolder(HWND owner, std::wstring& path)
    {
        IFileDialog* dialog = nullptr;
        HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                      IID_PPV_ARGS(&dialog));
        if (FAILED(hr))
            return false;

        DWORD options = 0;
        dialog->GetOptions(&options);
        dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_PATHMUSTEXIST);
        dialog->SetTitle(L"选择文件夹");

        bool ok = false;
        if (SUCCEEDED(dialog->Show(owner)))
        {
            IShellItem* item = nullptr;
            if (SUCCEEDED(dialog->GetResult(&item)))
            {
                PWSTR displayName = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &displayName)))
                {
                    path = displayName;
                    CoTaskMemFree(displayName);
                    ok = true;
                }
                item->Release();
            }
        }

        dialog->Release();
        return ok && !path.empty();
    }

    void ReloadList(HWND hDlg, const std::vector<std::wstring>& folders)
    {
        HWND list = GetDlgItem(hDlg, IDC_FOLDER_LIST);
        SendMessageW(list, LB_RESETCONTENT, 0, 0);
        for (const auto& folder : folders)
            SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(folder.c_str()));
    }

    void CollectList(HWND hDlg, std::vector<std::wstring>& folders)
    {
        HWND list = GetDlgItem(hDlg, IDC_FOLDER_LIST);
        folders.clear();
        const int count = static_cast<int>(SendMessageW(list, LB_GETCOUNT, 0, 0));
        for (int i = 0; i < count; ++i)
        {
            const int len = static_cast<int>(SendMessageW(list, LB_GETTEXTLEN, i, 0));
            std::wstring text(static_cast<size_t>(len) + 1, L'\0');
            SendMessageW(list, LB_GETTEXT, i, reinterpret_cast<LPARAM>(text.data()));
            text.resize(static_cast<size_t>(len));
            if (!text.empty())
                folders.push_back(text);
        }
    }

    void CenterOnOwner(HWND hDlg)
    {
        HWND owner = GetWindow(hDlg, GW_OWNER);
        if (!owner)
            return;

        RECT dlgRect{}, ownerRect{};
        GetWindowRect(hDlg, &dlgRect);
        GetWindowRect(owner, &ownerRect);

        const int width = dlgRect.right - dlgRect.left;
        const int height = dlgRect.bottom - dlgRect.top;
        const int x = ownerRect.left + (ownerRect.right - ownerRect.left - width) / 2;
        const int y = ownerRect.top + (ownerRect.bottom - ownerRect.top - height) / 2;
        SetWindowPos(hDlg, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    }

    INT_PTR CALLBACK DialogProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        auto* data = reinterpret_cast<DialogData*>(GetWindowLongPtrW(hDlg, DWLP_USER));

        switch (msg)
        {
        case WM_INITDIALOG:
        {
            data = reinterpret_cast<DialogData*>(lParam);
            SetWindowLongPtrW(hDlg, DWLP_USER, reinterpret_cast<LONG_PTR>(data));

            SetWindowTextW(hDlg, L"偏好设置");
            SetDlgItemTextW(hDlg, IDC_HINT, L"已选择的文件夹（左键托盘图标可展开其内容）：");
            SetDlgItemTextW(hDlg, IDC_ADD_FOLDER, L"添加...");
            SetDlgItemTextW(hDlg, IDC_REMOVE_FOLDER, L"删除");
            SetDlgItemTextW(hDlg, IDOK, L"确定");
            SetDlgItemTextW(hDlg, IDCANCEL, L"取消");

            ReloadList(hDlg, *data->folders);
            CenterOnOwner(hDlg);
            return TRUE;
        }

        case WM_COMMAND:
            switch (LOWORD(wParam))
            {
            case IDC_ADD_FOLDER:
            {
                std::wstring path;
                if (!PickFolder(hDlg, path))
                    return TRUE;

                const bool exists = std::any_of(
                    data->folders->begin(), data->folders->end(),
                    [&path](const std::wstring& item) { return item == path; });
                if (!exists)
                {
                    data->folders->push_back(path);
                    ReloadList(hDlg, *data->folders);
                }
                return TRUE;
            }

            case IDC_REMOVE_FOLDER:
            {
                HWND list = GetDlgItem(hDlg, IDC_FOLDER_LIST);
                const int sel = static_cast<int>(SendMessageW(list, LB_GETCURSEL, 0, 0));
                if (sel != LB_ERR && sel >= 0 &&
                    sel < static_cast<int>(data->folders->size()))
                {
                    data->folders->erase(data->folders->begin() + sel);
                    ReloadList(hDlg, *data->folders);
                }
                return TRUE;
            }

            case IDOK:
                CollectList(hDlg, *data->folders);
                EndDialog(hDlg, IDOK);
                return TRUE;

            case IDCANCEL:
                EndDialog(hDlg, IDCANCEL);
                return TRUE;

            default:
                break;
            }
            break;

        default:
            break;
        }

        return FALSE;
    }
}

namespace SettingsDialog
{
    bool Show(HWND owner, HINSTANCE hInst, std::vector<std::wstring>& folders)
    {
        DialogData data{ &folders };
        return DialogBoxParamW(hInst, MAKEINTRESOURCE(IDD_SETTINGS), owner,
                               DialogProc, reinterpret_cast<LPARAM>(&data)) == IDOK;
    }
}
