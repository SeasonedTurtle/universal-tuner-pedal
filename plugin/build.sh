#!/bin/sh
# Builds the VST3 and CLAP plugins into downloads/ for Linux and, if MinGW is installed, Windows.
# The Linux plugin only loads on systems at least as new as the one it is built on. For release
# builds set CC and CXX to conda-forge's gxx_linux-64 with sysroot_linux-64=2.28. Not Zig: its
# builds crash the DAW on exit.
# Debian/Ubuntu: apt install g++ make git zip g++-mingw-w64-x86-64
set -e
cd "$(dirname "$0")"
DPF_COMMIT=b2db699be0a10fb06690313ac5e097bfb4fe5d66
if [ -z "$DPF_PATH" ]; then
    DPF_PATH=$PWD/dpf
    [ -d dpf ] || git clone -q https://github.com/DISTRHO/DPF dpf
    git -C dpf checkout -q $DPF_COMMIT
fi
rm -rf build && mkdir -p build ../downloads
make -j4 DPF_PATH="$DPF_PATH" DPF_BUILD_DIR=build/linux-obj DPF_TARGET_DIR=build/linux >build/linux.log 2>&1 &
linux=$!
if command -v x86_64-w64-mingw32-g++ >/dev/null; then
    make -j4 DPF_PATH="$DPF_PATH" DPF_BUILD_DIR=build/windows-obj DPF_TARGET_DIR=build/windows \
        CC=x86_64-w64-mingw32-gcc CXX=x86_64-w64-mingw32-g++ AR=x86_64-w64-mingw32-ar STRIP=x86_64-w64-mingw32-strip \
        >build/windows.log 2>&1 || { tail -20 build/windows.log; exit 1; }
fi
wait $linux || { tail -20 build/linux.log; exit 1; }
for os in linux windows; do
    [ -d build/$os ] || continue
    rm -f ../downloads/UniversalTuner-$os.zip
    (cd build/$os && zip -qr ../../../downloads/UniversalTuner-$os.zip UniversalTuner.vst3 UniversalTuner.clap)
done
ls -l ../downloads
