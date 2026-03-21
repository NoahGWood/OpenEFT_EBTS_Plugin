set -e

LINUX_BUILD="build-linux"
WIN_BUILD="build-mingw"

echo "==> Configuring openeft-ebts-plugin (Linux)..."
cmake -S . -B $LINUX_BUILD -G Ninja -DCMAKE_BUILD_TYPE=Release

echo "==> Building openeft-ebts-plugin for Linux..."
cmake --build $LINUX_BUILD --config Release

echo "==> Running unit tests for openeft-ebts-plugin (Linux)..."
./build-linux/openeft-ebts-plugin/tests/openeft-ebts-plugin_tests

# echo "==> Running openeft-ebts-plugin (Linux)..."
# ./build-linux/openeft-ebts-plugin/openeft-ebts-plugin

# echo "==> Installing openeft-ebts-plugin (Linux)..."
# cmake --install $LINUX_BUILD --prefix release/linux/openeft-ebts-plugin

# echo "==> Configuring openeft-ebts-plugin (Windows)..."
# cmake -S . -B $WIN_BUILD -G Ninja \
#   -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mingw64.cmake \
#   -DCMAKE_BUILD_TYPE=Release

# echo "==> Building openeft-ebts-plugin for Windows..."
# cmake --build $WIN_BUILD --config Release

# echo "==> Running unit tests for openeft-ebts-plugin (Windows)..."
# wine build-mingw/openeft-ebts-plugin/tests/openeft-ebts-plugin_tests | cat



# echo "==> Bundling MinGW runtime DLLs..."

# DLLSRC="/usr/x86_64-w64-mingw32/lib"

# cp "$DLLSRC/libwinpthread-1.dll" release/windows/openeft-ebts-plugin/bin/ || true
# cp "$DLLSRC/libgcc_s_seh-1.dll" release/windows/openeft-ebts-plugin/bin/ || true
# cp "$DLLSRC/libstdc++-6.dll" release/windows/openeft-ebts-plugin/bin/ || true

# echo "==> Checking formatting..."
# tools/format_check.sh

# echo "==> Running static analysis (cert)..."
# tools/lint_cert.sh build

# echo "==> Running openeft-ebts-plugin (Windows via WINE)..."
# ./build/examples/minimal_app/project_minimal
# wine build-mingw/examples/minimal_app/project_minimal