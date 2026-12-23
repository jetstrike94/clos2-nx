@echo off
rem clos2-nx (2026-12-22): the memory predictor's recorder build (docs/memory-predictor.md, "Making a game's rules", step 3):
rem as cfg_pc.bat, in app\out\pc_miss, with RENUT_MISS_CENSUS. Then: tools\pc_ninja.ps1 -Dir app/out/pc_miss
call "%~dp0pc_env.bat" || exit /b 1
for %%I in ("%~dp0..") do set "ROOT=%%~fI"
cmake -S "%ROOT%\app" -B "%ROOT%\app\out\pc_miss" -G Ninja -DCMAKE_BUILD_TYPE=Release %REX_CMAKE_COMPILERS% -DREXGLUE_ENABLE_TRACY=OFF -DREXGLUE_USE_D3D12=ON -DREXGLUE_USE_VULKAN=ON "-DREXSDK_DIR=%ROOT%\sdk" -DBANJO_RENUT_RENDERER=ON -DKATAMARI_RENUT_HOOKS=ON -DRENUT_MISS_CENSUS=ON || exit /b 1
