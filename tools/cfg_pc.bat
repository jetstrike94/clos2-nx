@echo off
rem clos2-nx (2026-12-22): configures app\out\pc with Renut's renderer and its hooks (this game's addresses).
call "%~dp0pc_env.bat" || exit /b 1
set "ROOT=%~dp0.."
cmake -S "%ROOT%\app" -B "%ROOT%\app\out\pc" -G Ninja -DCMAKE_BUILD_TYPE=Release %REX_CMAKE_COMPILERS% -DREXGLUE_ENABLE_TRACY=OFF -DREXGLUE_USE_D3D12=ON -DREXGLUE_USE_VULKAN=ON "-DREXSDK_DIR=%ROOT%\sdk" -DBANJO_RENUT_RENDERER=ON -DKATAMARI_RENUT_HOOKS=ON || exit /b 1
