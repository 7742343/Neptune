// Offline only. No registry adapter, controller initialization or application startup.
#include "win32_storage.hpp"
#include <iostream>
#include <new>
#include <string_view>

namespace {
using namespace neptune::config;

// Write native text to an interactive Windows console and UTF-8 to pipes.
void message(const std::wstring& text) {
    const HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(out, &mode)) {
        DWORD written = 0;
        WriteConsoleW(out, text.c_str(), static_cast<DWORD>(text.size()), &written, nullptr);
    } else {
        const int n = static_cast<int>(text.size());
        const auto length = WideCharToMultiByte(CP_UTF8,0,text.data(),n,nullptr,0,nullptr,nullptr);
        std::string utf8(length, '\0');
        WideCharToMultiByte(CP_UTF8,0,text.data(),n,utf8.data(),length,nullptr,nullptr);
        std::cout << utf8;
    }
}

const wchar_t* description(FileIssue issue) {
    switch (issue) {
    case FileIssue::none: return L"校验通过";
    case FileIssue::missing: return L"文件不存在";
    case FileIssue::read_failed: return L"无法读取，请检查路径、权限和文件占用情况";
    case FileIssue::corrupt: return L"文件为空、记录损坏或校验值不匹配";
    case FileIssue::newer_version: return L"文件版本较新，请使用支持该版本的工具";
    case FileIssue::invalid_fields: return L"缺少必要字段或字段长度有误";
    case FileIssue::lock_failed: return L"无法取得写入锁，请检查目录权限或稍后重试";
    case FileIssue::create_failed: return L"无法在同一目录创建临时文件";
    case FileIssue::write_failed: return L"写入临时文件失败";
    case FileIssue::flush_failed: return L"临时文件刷新或关闭失败";
    case FileIssue::publish_failed: return L"替换文件失败，请检查文件占用情况和目录权限";
    case FileIssue::healthy_primary: return L"主文件正常，已取消恢复";
    case FileIssue::conflict: return L"已有不同的损坏副本，请先另存该副本再重试";
    case FileIssue::read_only_adapter: return L"当前存储不支持写入";
    case FileIssue::backup_rollback_failed: return L"未能回退备份，请检查两个文件";
    case FileIssue::backup_available: return L"已有可用备份，请先恢复";
    }
    return L"无法完成操作";
}
void report(FileResult result) {
    std::wstring name = L"Neptune.conf";
    if (result.part == ConfigPart::backup) name += L".bak";
    if (result.part == ConfigPart::damaged) name += L".damaged";
    message(name + L"  " + description(result.issue) + L"\n");
}
} // namespace

int wmain(int argc, wchar_t** argv) try {
    const std::wstring_view mode = argc > 1 ? argv[1] : L"";
    if (argc != 3 || !*argv[2] || (mode != L"--check" && mode != L"--restore")) {
        message(L"用法  config_file_tool.exe --check <配置目录>\n"
                L"      config_file_tool.exe --restore <配置目录>\n");
        return 2;
    }
    Win32StorageContext ctx{GetProcessHeap(),nullptr,nullptr,[](std::size_t){throw std::bad_alloc();}};
    const LocalStore store{make_win32_file_api(ctx),{},ConfigPath(argv[2]),nullptr,nullptr};
    if (mode == L"--check") {
        const auto primary = inspect_config(store, ConfigPart::primary);
        const auto backup = inspect_config(store, ConfigPart::backup);
        report(primary);
        report(backup);
        if (backup.ok() && (primary.issue == FileIssue::missing || primary.issue == FileIssue::corrupt ||
                            primary.issue == FileIssue::invalid_fields))
            message(L"备份通过校验。使用 --restore 可尝试恢复。\n");
        return primary.ok() && (backup.ok() || backup.issue == FileIssue::missing) ? 0 : 1;
    }
    const auto restored = restore_config_backup(store);
    if (!restored.ok()) {
        report(restored);
        return 1;
    }
    message(L"已恢复 Neptune.conf，保留了 Neptune.conf.bak。\n");
    return 0;
} catch (const std::exception&) {
    std::cerr << "Could not complete the configuration file operation.\n";
    return 1;
}
