@echo off
rem clos2-nx (2026-12-22): the check build (docs/clos2-near-exact.md): three of the not-exact checks at once,
rem as cfg_pc.bat, in app\out\pc_check, with the stale-read census, the merged loads check and the late forms check. Then: tools\pc_ninja.ps1 -Dir app/out/pc_check
call "%~dp0pc_env.bat" || exit /b 1
for %%I in ("%~dp0..") do set "ROOT=%%~fI"
cmake -S "%ROOT%\app" -B "%ROOT%\app\out\pc_check" -G Ninja -DCMAKE_BUILD_TYPE=Release %REX_CMAKE_COMPILERS% -DREXGLUE_ENABLE_TRACY=OFF -DREXGLUE_USE_D3D12=ON -DREXGLUE_USE_VULKAN=ON "-DREXSDK_DIR=%ROOT%\sdk" -DBANJO_RENUT_RENDERER=ON -DKATAMARI_RENUT_HOOKS=ON -DSSASR_STALE_CENSUS=ON -DRENUT_HOT_MERGED_LOADS_VERIFY=ON -DRENUT_LATE_FORMS_CHECK=ON || exit /b 1
