vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO Takatochi/goforge
    REF "v${VERSION}"
    SHA512 56c1c4cac3f4182014e756b72b5b4668d104105296051ffaaf573cbf329f08ce3c2114c19020d0d6194ed169f5ef10e7f08c3e2499edef76b83bf191a11f7ef7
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
        -DGOFORGE_INSTALL=ON
        ${FEATURE_OPTIONS}
)

vcpkg_cmake_install()
vcpkg_cmake_config_fixup(CONFIG_PATH lib/cmake/goforge)

file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug" "${CURRENT_PACKAGES_DIR}/lib")

vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
