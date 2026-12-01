cmake_minimum_required(VERSION 4.2)
include("${CMAKE_CURRENT_LIST_DIR}/../cmake/SnowShotLicenseBundle.cmake")
snow_write_license_bundle(
    SOURCE_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/../snow_shot"
    THIRD_PARTY_DIRECTORY "${THIRD_PARTY_DIR}"
    OUTPUT "${NOTICE_FILE}"
    PRODUCT "Snow Shot")
