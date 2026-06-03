include("C:/Users/kotas/Documents/test3/build/Desktop_Qt_6_10_1_shared_MinGW_w64_MINGW64_MSYS2-Release/.qt/QtDeploySupport.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/test3-plugins.cmake" OPTIONAL)
set(__QT_DEPLOY_I18N_CATALOGS "qtbase")

qt6_deploy_runtime_dependencies(
    EXECUTABLE "C:/Users/kotas/Documents/test3/build/Desktop_Qt_6_10_1_shared_MinGW_w64_MINGW64_MSYS2-Release/test3.exe"
    GENERATE_QT_CONF
)
