#include "local_application.hpp"
#include <exception>
#include <stdexcept>
#include <utility>

int WINAPI WinMain(HINSTANCE,HINSTANCE,LPSTR,int){
    try{
        neptune::application::LocalApplicationFiles files;
        const auto api=neptune::startup_local::windows_path_api();
        if(neptune::startup_local::query_windows_paths(files.paths,files.package)!=neptune::startup_local::PathStatus::ready)
            throw std::runtime_error("Cannot resolve application paths");
        neptune::startup_local::install_runtime_directory(files.paths,api);
        files.vmm_directory=files.package/"runtime";files.embree_directory=files.vmm_directory;
        // All dependent owners live until the original process shutdown path.
        // No destructor unwinds underneath a still-running render worker.
        auto* application=new neptune::application::LocalApplication(std::move(files));
        application->run();
    }catch(const std::exception& e){
        MessageBoxA(nullptr,e.what(),"Neptune",MB_OK|MB_ICONERROR);ExitProcess(1);
    }
}
