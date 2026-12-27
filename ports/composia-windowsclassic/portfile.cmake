vcpkg_check_linkage(ONLY_STATIC_LIBRARY)
# Build the checkout containing this overlay. Bump the port version when its sources change.
get_filename_component(source "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)

find_program(clang_cl clang-cl HINTS "$ENV{VSINSTALLDIR}/VC/Tools/Llvm/x64/bin" "$ENV{ProgramFiles}/LLVM/bin" REQUIRED)
vcpkg_cmake_configure(SOURCE_PATH "${source}"
    OPTIONS "-DCMAKE_CXX_COMPILER=${clang_cl}" -DCMAKE_REQUIRE_FIND_PACKAGE_Composia=ON
        -DCMAKE_UNITY_BUILD=ON -DCMAKE_UNITY_BUILD_BATCH_SIZE=16
        -DCOMPOSIA_WINDOWSCLASSIC_INSTALL=ON -DCOMPOSIA_WINDOWSCLASSIC_GALLERY=OFF -DCOMPOSIA_WINDOWSCLASSIC_TESTS=OFF)
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(PACKAGE_NAME ComposiaWindowsClassic CONFIG_PATH lib/cmake/ComposiaWindowsClassic)
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include" "${CURRENT_PACKAGES_DIR}/debug/share")
vcpkg_install_copyright(FILE_LIST "${source}/LICENSE")
