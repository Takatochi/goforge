vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO Takatochi/goforge
    REF "v${VERSION}"
    SHA512 dd58fed8b8c7470b2c0d09d808ef22c368fa6db13c2cc382d1dfb546b9ddac02ca542fa78047029a88661bf15679d2e7b8ad44bb7faa9fb6da7b34d05a4100b2
    HEAD_REF main
)

vcpkg_check_features(OUT_FEATURE_OPTIONS FEATURE_OPTIONS
    FEATURES
        sqlite GOFORGE_ENABLE_SQLITE
)

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DGOFORGE_BUILD_TESTS=OFF
        -DGOFORGE_BUILD_EXAMPLES=OFF
        -DGOFORGE_BUILD_BENCHMARKS=OFF
        -DGOFORGE_BUILD_TOOLS=OFF
        -DGOFORGE_INSTALL=ON
        ${FEATURE_OPTIONS}
)

vcpkg_cmake_install()
vcpkg_cmake_config_fixup(CONFIG_PATH lib/cmake/goforge)

file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug" "${CURRENT_PACKAGES_DIR}/lib")

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
