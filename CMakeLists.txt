cmake_minimum_required(VERSION 3.21)
project(W3DEdit LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

# --- Core library (no GUI dependency) ----------------------------------------
add_library(w3dcore STATIC
    src/w3dcore/ChunkTree.cpp
    src/w3dcore/W3dModel.cpp
    src/w3dcore/TextureLocator.cpp
)
target_include_directories(w3dcore PUBLIC src/w3dcore)

# --- Round-trip test (core only) ---------------------------------------------
enable_testing()
add_executable(roundtrip_test tests/roundtrip_test.cpp)
target_link_libraries(roundtrip_test PRIVATE w3dcore)
add_test(NAME roundtrip
         COMMAND roundtrip_test "${CMAKE_SOURCE_DIR}/Data")

add_executable(edit_test tests/edit_test.cpp)
target_link_libraries(edit_test PRIVATE w3dcore)

add_executable(w3dtool tools/w3dtool.cpp)
target_link_libraries(w3dtool PRIVATE w3dcore)

# Noise filter must change geometry then revert byte-exact (reversibility).
add_test(NAME noise_reversible
         COMMAND w3dtool "${CMAKE_SOURCE_DIR}/Data/AVLeopard.W3D" --noise)
add_test(NAME noise_reversible_skin
         COMMAND w3dtool "${CMAKE_SOURCE_DIR}/Data/AIRNGR_SKN.w3d" --noise)
add_test(NAME edit_fidelity
         COMMAND edit_test "${CMAKE_SOURCE_DIR}/Data/AVLeopard.W3D")
# Skin model: rename must preserve the external skeleton (HLOD HierarchyName).
add_test(NAME edit_fidelity_skin
         COMMAND edit_test "${CMAKE_SOURCE_DIR}/Data/AIRNGR_SKN.w3d")
# Skeleton file: bone rename must stick without disturbing the pivot structure
# (a *_SKL has no textures, so edit_test cannot cover it).
add_test(NAME bone_rename_skeleton
         COMMAND w3dtool "${CMAKE_SOURCE_DIR}/Data/AIRNGR_SKL.W3D" --renamebone)
add_test(NAME bone_rename_hierarchy
         COMMAND w3dtool "${CMAKE_SOURCE_DIR}/Data/AVLeopard.W3D" --renamebone)

# Geometry export settings (shadow, two-sided, collision, ...): edits must
# stick, touch only header bytes, and revert byte-exact.
add_test(NAME geometry_settings
         COMMAND w3dtool "${CMAKE_SOURCE_DIR}/Data/AVLeopard.W3D" --geoflags)
add_test(NAME geometry_settings_skin
         COMMAND w3dtool "${CMAKE_SOURCE_DIR}/Data/AIRNGR_SKN.w3d" --geoflags)
add_test(NAME geometry_settings_teslacoil
         COMMAND w3dtool "${CMAKE_SOURCE_DIR}/Data/NBTeslaCoil_a.W3D" --geoflags)

# --- GUI application (Qt6) ----------------------------------------------------
option(W3DEDIT_BUILD_GUI "Build the Qt GUI application" ON)
if(W3DEDIT_BUILD_GUI)
    find_package(Qt6 COMPONENTS Widgets OpenGLWidgets QUIET)
    if(Qt6_FOUND)
        qt_standard_project_setup()
        qt_add_executable(W3DEdit
            src/gui/main.cpp
            src/gui/MainWindow.cpp
            src/gui/ViewportWidget.cpp
            src/gui/SubobjectTree.cpp
            src/gui/MaterialPanel.cpp
            src/gui/MaterialListWidget.cpp
            src/gui/EditMeshTexturesDialog.cpp
            src/gui/EditPreset.cpp
            src/gui/BatchExportDialog.cpp
            src/gui/GeometrySettingsDialog.cpp
            src/gui/OptionsDialog.cpp
            src/gui/TextureDecoder.cpp
        )
        target_include_directories(W3DEdit PRIVATE src/gui third_party)
        target_link_libraries(W3DEdit PRIVATE
            w3dcore Qt6::Widgets Qt6::OpenGLWidgets)
        set_target_properties(W3DEdit PROPERTIES WIN32_EXECUTABLE ON)
    else()
        message(WARNING "Qt6 not found; skipping GUI target. "
                        "Set CMAKE_PREFIX_PATH to your Qt install.")
    endif()
endif()
