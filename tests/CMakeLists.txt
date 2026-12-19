set(ZIO_TESTS
    Physics3DTest
    Physics2DTest
    UITest
    DockTest
    WidgetsTest
    GltfTest
    SpriteAnimationTest
    SkeletonTest
    ScriptTest
    CSharpScriptTest
    PackageTest
    LightTest
    PrefabTest
    AudioTest
    Graphics2DTest
    TrustListTest
    SyntaxTest
    InterfaceTest
    PatchTest
    NetworkTest
)

foreach(testName IN LISTS ZIO_TESTS)
    add_executable(${testName} ${testName}.cpp)
    target_link_libraries(${testName} PRIVATE zio::engine)
    target_compile_options(${testName} PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    add_test(NAME ${testName} COMMAND ${testName})
endforeach()

if(NOT WIN32)
    zio_export_engine(ScriptTest)
    zio_export_engine(CSharpScriptTest)
endif()

add_executable(WindowSmokeTest WindowSmokeTest.cpp)
target_link_libraries(WindowSmokeTest PRIVATE zio::engine)
target_compile_definitions(WindowSmokeTest PRIVATE ZIO_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")
target_compile_options(WindowSmokeTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
add_test(NAME WindowSmokeTest COMMAND WindowSmokeTest)
set_tests_properties(WindowSmokeTest PROPERTIES SKIP_RETURN_CODE 77)

add_executable(RenderTest RenderTest.cpp)
target_link_libraries(RenderTest PRIVATE zio::engine)
target_compile_definitions(RenderTest PRIVATE ZIO_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")
target_compile_options(RenderTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
add_test(NAME RenderTest COMMAND RenderTest)
set_tests_properties(RenderTest PROPERTIES SKIP_RETURN_CODE 77)

if(TRUE)
    add_executable(CodePanelTest CodePanelTest.cpp ../tools/zio_editor/src/ui/CodePanel.cpp)
    target_include_directories(CodePanelTest PRIVATE ../tools/zio_editor/src ../src)
    target_link_libraries(CodePanelTest PRIVATE zio::engine)
    target_compile_options(CodePanelTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    add_test(NAME CodePanelTest COMMAND CodePanelTest)
endif()

if(TARGET zio_editor)
    add_executable(DebuggerTest DebuggerTest.cpp
        ../tools/zio_editor/src/debug/NativeDebugger.cpp
        ../tools/zio_editor/src/debug/LuaDebugger.cpp
        ../tools/zio_editor/src/debug/ManagedDebugger.cpp
        ../tools/zio_editor/src/debug/Netcoredbg.cpp
        ../tools/zio_editor/src/core/ProjectTemplates.cpp
        ../tools/zio_editor/src/project/ProjectManager.cpp)
    target_include_directories(DebuggerTest PRIVATE ../tools/zio_editor/src ../src)
    target_compile_definitions(DebuggerTest PRIVATE ZIO_EDITOR_EXE="$<TARGET_FILE:zio_editor>")
    target_link_libraries(DebuggerTest PRIVATE zio::engine)
    if(WIN32)
        target_link_libraries(DebuggerTest PRIVATE dbghelp winhttp bcrypt)
    endif()
    target_compile_options(DebuggerTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    add_dependencies(DebuggerTest zio_editor)
    add_test(NAME DebuggerTest COMMAND DebuggerTest)
    set_tests_properties(DebuggerTest PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 400)
endif()

if(TRUE)
    add_executable(CodeEditorsTest CodeEditorsTest.cpp ../tools/zio_editor/src/core/CodeEditors.cpp)
    target_include_directories(CodeEditorsTest PRIVATE ../tools/zio_editor/src ../src)
    if(WIN32)
        target_link_libraries(CodeEditorsTest PRIVATE shell32)
    endif()
    target_compile_options(CodeEditorsTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    add_test(NAME CodeEditorsTest COMMAND CodeEditorsTest)
endif()

add_executable(LuaTest LuaTest.cpp)
target_link_libraries(LuaTest PRIVATE zio::engine)
target_compile_options(LuaTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
add_test(NAME LuaTest COMMAND LuaTest)

if(TARGET zio_editor)
    add_executable(QuickFixTest QuickFixTest.cpp ../tools/zio_editor/src/core/ScriptErrors.cpp)
    target_include_directories(QuickFixTest PRIVATE ../tools/zio_editor/src)
    target_link_libraries(QuickFixTest PRIVATE zio::engine)
    target_compile_options(QuickFixTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    add_test(NAME QuickFixTest COMMAND QuickFixTest)
    set_tests_properties(QuickFixTest PROPERTIES TIMEOUT 600)
endif()

add_executable(AssetFilesTest AssetFilesTest.cpp
    ../tools/zio_editor/src/core/AssetFiles.cpp
    ../tools/zio_editor/src/project/ProjectManager.cpp)
target_include_directories(AssetFilesTest PRIVATE ../tools/zio_editor/src ../src)
target_link_libraries(AssetFilesTest PRIVATE zio::engine)
target_compile_options(AssetFilesTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
add_test(NAME AssetFilesTest COMMAND AssetFilesTest)

add_executable(TemplateTest TemplateTest.cpp
    ../tools/zio_editor/src/core/ProjectTemplates.cpp
    ../tools/zio_editor/src/core/RecentProject.cpp
    ../tools/zio_editor/src/project/ProjectManager.cpp)
target_include_directories(TemplateTest PRIVATE ../tools/zio_editor/src ../src)
target_link_libraries(TemplateTest PRIVATE zio::engine)
target_compile_options(TemplateTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
add_test(NAME TemplateTest COMMAND TemplateTest)

add_executable(ProjectInfoTest ProjectInfoTest.cpp
    ../tools/zio_editor/src/project/ProjectManager.cpp)
target_include_directories(ProjectInfoTest PRIVATE ../tools/zio_editor/src ../src)
target_link_libraries(ProjectInfoTest PRIVATE zio::engine)
target_compile_options(ProjectInfoTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
add_test(NAME ProjectInfoTest COMMAND ProjectInfoTest)

add_executable(ReleaseNotesTest ReleaseNotesTest.cpp
    ../tools/zio_editor/src/update/ReleaseNotes.cpp)
target_include_directories(ReleaseNotesTest PRIVATE ../tools/zio_editor/src ../src)
target_link_libraries(ReleaseNotesTest PRIVATE zio::engine)
target_compile_options(ReleaseNotesTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
add_test(NAME ReleaseNotesTest COMMAND ReleaseNotesTest)

if(WIN32)
    add_executable(ExeResourcesTest ExeResourcesTest.cpp
        ../tools/zio_editor/src/core/GameExport.cpp
        ../tools/zio_editor/src/project/ProjectManager.cpp)
    target_include_directories(ExeResourcesTest PRIVATE ../tools/zio_editor/src ../src)
    target_compile_definitions(ExeResourcesTest PRIVATE ZIO_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")
    target_link_libraries(ExeResourcesTest PRIVATE zio::engine version)
    target_compile_options(ExeResourcesTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    add_test(NAME ExeResourcesTest COMMAND ExeResourcesTest)
endif()
