#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <filesystem>

namespace neptune::startup_local {
// CB8B..CCE7. The data directory is derived from GetWindowsDirectoryA;
// it is NOT the executable's containing directory (the separate 28F000).
struct Paths {
    std::string full_image_name;       // 28F008
    std::string executable_directory;  // 28F000
    std::string runtime_directory;     // 28F010
    std::size_t basename_offset=0;     // 28EFF8 points into 28F008
    const char* executable_basename()const noexcept{return full_image_name.c_str()+basename_offset;}
};
struct PathApi {
    void* user;
    bool(*image_name)(void*,char*,std::uint32_t*); // current process, flags0
    std::uint32_t(*long_name)(void*,const char*,char*,std::uint32_t);
    std::uint32_t(*windows_directory)(void*,char*,std::uint32_t);
    bool(*exists)(void*,const char*);
    bool(*create_directory)(void*,const char*);
    bool(*dll_directory)(void*,const char*);
};
enum class PathStatus { ready, image_name_failed, long_name_failed, windows_directory_failed, invalid_path };
// Original success domain: NUL-terminated ANSI paths fitting the original
// 260-byte buffers. Failed/oversized API outputs are not usable path inputs.
// Failure leaves the previous Paths unchanged. No file/search-path mutation.
PathStatus query_paths(const PathApi&,Paths&);
// Production filesystem path stays UTF-16. Narrow image metadata is UTF-8;
// the original fixed-name EXE and Windows-sibling data directory stay intact.
PathStatus query_windows_paths(Paths&,std::filesystem::path& package);
// CCB3..CCDF. Preserve original existence test and ignored create/set return
// values. Run only in the application process, after query_paths succeeded.
void install_runtime_directory(const Paths&,const PathApi&);
PathApi windows_path_api()noexcept;
}
