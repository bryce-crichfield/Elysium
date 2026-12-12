# The services behind Interfaces/: assets, audio, scenes, scripting, networking, logging.
# Web/ holds the browser's stand-ins; they build everywhere so the unit tests cover them, while
# the desktop audio (PortAudio) and network (ENet) services don't build for the browser at all.
file(GLOB_RECURSE SERVICES_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
if(EMSCRIPTEN)
    list(REMOVE_ITEM SERVICES_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/AudioService.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/NetworkService.cpp
    )
endif()
# C# scripting (Dotnet/) hosts the .NET runtime through nethost/hostfxr, from the host pack the
# .NET SDK installs. Desktop only; without an SDK it's left out and C# projects refuse to open.
list(FILTER SERVICES_SOURCES EXCLUDE REGEX "/Dotnet/")
if(NOT EMSCRIPTEN)
    find_program(DOTNET_EXECUTABLE dotnet)
    if(DOTNET_EXECUTABLE)
        file(REAL_PATH "${DOTNET_EXECUTABLE}" DOTNET_EXECUTABLE)
        get_filename_component(DOTNET_ROOT "${DOTNET_EXECUTABLE}" DIRECTORY)
        if(WIN32)
            set(DOTNET_RID win-x64)
        else()
            set(DOTNET_RID linux-x64)
        endif()
        file(GLOB DOTNET_HOST_DIRS LIST_DIRECTORIES true
            "${DOTNET_ROOT}/packs/Microsoft.NETCore.App.Host.${DOTNET_RID}/*/runtimes/${DOTNET_RID}/native")
        list(SORT DOTNET_HOST_DIRS COMPARE NATURAL ORDER DESCENDING)
        list(GET DOTNET_HOST_DIRS 0 NETHOST_DIR)
    endif()
    if(NETHOST_DIR)
        set(ELYSIUM_DOTNET ON)
        message(STATUS "C# scripting: nethost from ${NETHOST_DIR}")
    else()
        message(STATUS "C# scripting: off (no .NET SDK found)")
    endif()
endif()
if(ELYSIUM_DOTNET)
    file(GLOB DOTNET_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/Dotnet/*.cpp")
    list(APPEND SERVICES_SOURCES ${DOTNET_SOURCES})
endif()

add_library(ElysiumServices OBJECT ${SERVICES_SOURCES})
if(ELYSIUM_DOTNET)
    target_compile_definitions(ElysiumServices PUBLIC ELYSIUM_DOTNET)
    target_include_directories(ElysiumServices PRIVATE ${NETHOST_DIR})
    if(WIN32)
        # MinGW links the DLL directly (nethost.lib is MSVC's); it's copied next to the exe.
        target_link_libraries(ElysiumServices PUBLIC "${NETHOST_DIR}/nethost.dll")
        file(COPY "${NETHOST_DIR}/nethost.dll" DESTINATION ${ELYSIUM_BINARY_DIR})
    else()
        target_link_libraries(ElysiumServices PUBLIC "${NETHOST_DIR}/libnethost.a")
    endif()

    # The C# side of the components (Elysium.Components.g.cs), generated from the registry by a
    # tool built from the engine's layers, before any C# builds.
    add_executable(GenerateBindings "${CMAKE_SOURCE_DIR}/Source/Dotnet/GenerateBindings.cpp")
    target_link_libraries(GenerateBindings PRIVATE ElysiumCore ElysiumServices)
    set(BINDINGS_FILE "${ELYSIUM_BUILD_DIR}/Dotnet/Generated/Components.g.cs")
    file(MAKE_DIRECTORY "${ELYSIUM_BUILD_DIR}/Dotnet/Generated")
    add_custom_target(CSharpBindings
        COMMAND GenerateBindings "${BINDINGS_FILE}"
        COMMENT "Generating C# component bindings"
        VERBATIM)

    # Each project whose Project.xml scripts in C# gets a Scripts.csproj generated into Build/,
    # compiling its Scripts/**/*.cs; the assemblies land in Binary/Dotnet/<Project>, where
    # DotnetScriptService looks. dotnet build runs with every engine build (it's incremental).
    file(GLOB PROJECT_FILES "${CMAKE_SOURCE_DIR}/Projects/*/Project.xml")
    foreach(projectXml ${PROJECT_FILES})
        file(STRINGS "${projectXml}" csharp REGEX "<ScriptLanguage>[ \t]*CSharp[ \t]*</ScriptLanguage>")
        if(NOT csharp)
            continue()
        endif()
        get_filename_component(projectDir "${projectXml}" DIRECTORY)
        get_filename_component(SCRIPTS_PROJECT_NAME "${projectDir}" NAME)
        set(SCRIPTS_SOURCE_DIR "${projectDir}/Scripts")
        set(SCRIPTS_OUTPUT_DIR "${ELYSIUM_BINARY_DIR}/Dotnet/${SCRIPTS_PROJECT_NAME}")
        set(ELYSIUM_CSPROJ "${CMAKE_SOURCE_DIR}/Source/Dotnet/Elysium.csproj")
        set(csproj "${ELYSIUM_BUILD_DIR}/Dotnet/${SCRIPTS_PROJECT_NAME}/Scripts.csproj")
        configure_file("${CMAKE_SOURCE_DIR}/Source/Dotnet/Scripts.csproj.in" "${csproj}" @ONLY)
        list(APPEND SCRIPT_CSPROJS "${csproj}")
        add_custom_target(${SCRIPTS_PROJECT_NAME}Scripts ALL
            COMMAND "${DOTNET_EXECUTABLE}" build "${csproj}" -nologo -v q
            COMMENT "Building ${SCRIPTS_PROJECT_NAME} C# scripts"
            VERBATIM)
        add_dependencies(${SCRIPTS_PROJECT_NAME}Scripts CSharpBindings)
    endforeach()

    # One solution over the engine's and every game's C# projects, for editors (VS Code's C#
    # extension: dotnet.defaultSolution). Remade on each configure, so new projects join it.
    set(DOTNET_SOLUTION "${ELYSIUM_BUILD_DIR}/Dotnet/Elysium.sln")
    file(REMOVE "${DOTNET_SOLUTION}")
    execute_process(
        COMMAND "${DOTNET_EXECUTABLE}" new sln --name Elysium --format sln --output "${ELYSIUM_BUILD_DIR}/Dotnet"
        COMMAND_ERROR_IS_FATAL ANY OUTPUT_QUIET)
    execute_process(
        COMMAND "${DOTNET_EXECUTABLE}" sln "${DOTNET_SOLUTION}" add
                "${CMAKE_SOURCE_DIR}/Source/Dotnet/Elysium.csproj" ${SCRIPT_CSPROJS}
        COMMAND_ERROR_IS_FATAL ANY OUTPUT_QUIET)
endif()

target_link_libraries(ElysiumServices PUBLIC ElysiumCore)
if(NOT EMSCRIPTEN)
    target_link_libraries(ElysiumServices PRIVATE enet portaudio_static)
    target_include_directories(ElysiumServices PRIVATE
        ${CMAKE_SOURCE_DIR}/Vendor/enet/include
        ${portaudio_SOURCE_DIR}/include
    )
endif()
