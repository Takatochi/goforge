vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO Takatochi/goforge
    REF "v${VERSION}"
    SHA512 99e4b4da376aa77c9db6f1e2a966b4c3ec2732442fe94a5b6c505cbca0d8aaf922c6d752db2665f2d1fedf8665c46079de9bff4f395468d38a5a9341f293b649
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
