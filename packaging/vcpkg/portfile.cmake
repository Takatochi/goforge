vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO Takatochi/goforge
    REF "v${VERSION}"
    SHA512 e39f19e9cc58c5995b23f5b0ffdc2ccb3f481e7e9102aa036a2679a6b692b2b197a9bc159028fc701c8339ac4b5f7084b73f07efd9aa820d230ce2808f45c882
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
