#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
build="${1:-build/linux-release}"
dist="$(realpath -m "${2:-dist/linux}")"

cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release
cmake --build "$build" --parallel "${BUILD_JOBS:-2}"
ctest --test-dir "$build" --output-on-failure
cmake --install "$build" --prefix "$dist"

# Older Qt releases do not generate a Linux deployment script. Use an
# installed linuxdeployqt when requested, and always complete the folder
# package with the libraries/plugins used by this exact Qt installation.
if [[ "${USE_LINUXDEPLOYQT:-0}" == 1 ]]; then
    command -v linuxdeployqt >/dev/null
    linuxdeployqt "$dist/bin/Currency" -bundle-non-qt-libs
fi

if command -v qmake6 >/dev/null; then
    qt_query="$(command -v qmake6)"
elif command -v qmake >/dev/null; then
    qt_query="$(command -v qmake)"
else
    echo "Install the Qt 6 development package (qmake6 is needed to locate its plugins)." >&2
    exit 1
fi
plugin_dir="${QT_PLUGIN_SOURCE:-$("$qt_query" -query QT_INSTALL_PLUGINS)}"
[[ -d "$plugin_dir" ]] || { echo "Missing Qt plugin directory: $plugin_dir" >&2; exit 1; }

mkdir -p "$dist/lib" "$dist/plugins"
for kind in platforms xcbglintegrations platformthemes platforminputcontexts sqldrivers imageformats iconengines tls wayland-decoration-client wayland-graphics-integration-client wayland-shell-integration; do
    if [[ -d "$plugin_dir/$kind" ]]; then
        mkdir -p "$dist/plugins/$kind"
        while IFS= read -r -d '' plugin; do
            cp -L -- "$plugin" "$dist/plugins/$kind/"
        done < <(find "$plugin_dir/$kind" -maxdepth 1 -name '*.so' -print0)
    fi
done
[[ -f "$dist/plugins/platforms/libqoffscreen.so" && -f "$dist/plugins/sqldrivers/libqsqlite.so" ]] || {
    echo 'Required Qt platform or SQLite driver is missing; install qt6-qpa-plugins and libqt6sql6-sqlite.' >&2
    exit 1
}

# Collect all Qt shared libraries required by the executable and installed
# plugins, including soft runtime links not present in the executable itself.
for binary in "$dist/bin/Currency" "$dist"/plugins/*/*.so; do
    while read -r soname libpath; do
        [[ "$soname" == libQt6*.so* && -f "$libpath" ]] || continue
        target="$dist/lib/$soname"
        [[ "$libpath" -ef "$target" ]] || cp -L -- "$libpath" "$target"
    done < <(ldd "$binary" | awk '$2 == "=>" {print $1, $3}')
done
[[ -f "$dist/lib/libQt6Core.so.6" ]] || { echo 'Qt runtime was not packaged.' >&2; exit 1; }

cat > "$dist/bin/qt.conf" <<'QTCONF'
[Paths]
Prefix=..
Plugins=plugins
QTCONF
install -m 755 scripts/run_linux.sh "$dist/run.sh"
QT_QPA_PLATFORM=offscreen "$dist/run.sh" --check
echo "Run: $dist/run.sh"
