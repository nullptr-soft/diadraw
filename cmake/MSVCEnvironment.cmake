# Finds MSVC for the Ninja presets when CMake runs from a plain PowerShell or Command Prompt window
# on Windows. Include it before project().
#
# MSVC's cl and link need PATH, INCLUDE and LIB set up the way a Visual Studio developer prompt sets
# them. When none of that is there (not in a developer prompt, and either cl is not on PATH with no
# other compiler named through CXX, CC or CMAKE_<LANG>_COMPILER, or this build folder was configured
# in a developer prompt before), this module:
#
#   1. picks a Visual Studio: for a build folder configured in a developer prompt, the one that prompt
#      used, with its toolset version and architectures (recorded then, or read from the cached cl's
#      path); otherwise the newest Visual Studio 2022 17.5 or later (any edition, or the Build Tools)
#      with the C++ tools for this machine's architecture, found with vswhere, which the Visual Studio
#      Installer keeps in one fixed place;
#   2. runs its VsDevCmd.bat and copies the PATH, INCLUDE, LIB and LIBPATH it sets into this CMake
#      process, so project() finds cl, rc, mt and Visual Studio's Ninja, and its checks compile;
#   3. hands INCLUDE and LIB to the build itself, as the standard include directories of C, C++ and
#      RC and as /LIBPATH link options, because `cmake --build` later runs the compiler from the same
#      plain shell, without that environment.
#
# The environment is cached, so a reconfigure that `cmake --build` starts gets it back without
# running VsDevCmd again; `cmake --fresh` looks again. A Visual Studio generator, a toolchain file,
# CXX or CC, or a compiler other than MSVC's cl given by its full path leaves everything as it is.
# A developer prompt keeps its own compiler (the module only records which one, for a later
# plain-shell configure); a build folder that has the environment cached keeps that one until
# `cmake --fresh`.

# Only for the Ninja and NMake generators: a Visual Studio generator finds MSVC itself, and a MinGW
# or MSYS one picks GCC on purpose.
if(NOT CMAKE_HOST_WIN32 OR NOT CMAKE_GENERATOR MATCHES "^(Ninja|NMake)" OR CMAKE_TOOLCHAIN_FILE)
  return()
endif()

# A configure that found no compiler still leaves the flag variables in the cache, empty, and every
# later configure keeps them, even once a compiler is found: a build without /EHsc, /O2 or /machine,
# until `cmake --fresh`. So drop empty flag entries before project(), which fills in a missing one
# from the compiler's defaults. An entry that is empty by default comes back empty. This also
# replaces a flag set to empty on purpose; set it to a single space (-DCMAKE_CXX_FLAGS_DEBUG=" ")
# to keep it empty.
foreach(_dd_config IN ITEMS "" _DEBUG _RELEASE _RELWITHDEBINFO _MINSIZEREL)
  foreach(_dd_var IN ITEMS CMAKE_C_FLAGS CMAKE_CXX_FLAGS CMAKE_RC_FLAGS CMAKE_EXE_LINKER_FLAGS
                           CMAKE_SHARED_LINKER_FLAGS CMAKE_MODULE_LINKER_FLAGS
                           CMAKE_STATIC_LINKER_FLAGS)
    if(DEFINED CACHE{${_dd_var}${_dd_config}} AND "$CACHE{${_dd_var}${_dd_config}}" STREQUAL "")
      unset(${_dd_var}${_dd_config} CACHE)
    endif()
  endforeach()
endforeach()
unset(_dd_config)
unset(_dd_var)

# MSVC's environment is only for MSVC: the compiler is not named yet, or it is cl (the windows
# preset's "cl", or the full path a developer prompt configure cached).
set(_dd_cl_or_none FALSE)
if(NOT CMAKE_CXX_COMPILER OR CMAKE_CXX_COMPILER MATCHES "(^|[/\\\\])[Cc][Ll](\\.[Ee][Xx][Ee])?$")
  set(_dd_cl_or_none TRUE)
endif()

# When the compiler found differs from the cached one, CMake deletes the cache and configures this
# build folder again in the same process, whose environment this module has set already: cache it
# again from there.
if("$ENV{DIADRAW_MSVC_ENV_LOADED}" STREQUAL "${CMAKE_BINARY_DIR}" AND _dd_cl_or_none
   AND NOT DEFINED CACHE{DIADRAW_MSVC_ENV_INCLUDE})
  foreach(_dd_name IN ITEMS PATH INCLUDE LIB LIBPATH)
    set(DIADRAW_MSVC_ENV_${_dd_name} "$ENV{${_dd_name}}"
        CACHE INTERNAL "${_dd_name} of the Visual Studio developer environment (MSVCEnvironment.cmake)")
  endforeach()
  unset(_dd_name)
endif()

if(NOT DEFINED CACHE{DIADRAW_MSVC_ENV_INCLUDE})
  if(DEFINED ENV{VSCMD_VER})
    # The stock "Developer Command Prompt" and "Developer PowerShell" shortcuts target x86.
    if("$ENV{VSCMD_ARG_TGT_ARCH}" STREQUAL "x86")
      message(FATAL_ERROR
        "This Visual Studio developer prompt targets 32-bit x86, which DiaDraw does not build for. "
        "Run CMake from a plain PowerShell or Command Prompt window, which finds the x64 or ARM64 "
        "compiler itself, or from an x64 Native Tools Command Prompt.")
    endif()
    # Remember this prompt's Visual Studio, toolset and architectures, so that a later configure
    # of this build folder from a plain shell sets up the same compiler (see below). A preset's
    # -DCMAKE_CXX_COMPILER=cl does not touch these, as it does the cached compiler path.
    if(NOT _dd_cl_or_none OR DEFINED ENV{CXX})
      unset(_dd_cl_or_none)
      return()
    endif()
    file(TO_CMAKE_PATH "$ENV{VSINSTALLDIR}" _dd_prompt_vs)
    string(REGEX REPLACE "/+$" "" _dd_prompt_vs "${_dd_prompt_vs}")
    set(DIADRAW_MSVC_PROMPT_VS "${_dd_prompt_vs}" CACHE INTERNAL "Visual Studio of the developer prompt")
    set(DIADRAW_MSVC_PROMPT_TOOLSET "$ENV{VCToolsVersion}" CACHE INTERNAL "Its MSVC toolset version")
    set(DIADRAW_MSVC_PROMPT_HOST "$ENV{VSCMD_ARG_HOST_ARCH}" CACHE INTERNAL "Its host architecture")
    set(DIADRAW_MSVC_PROMPT_TARGET "$ENV{VSCMD_ARG_TGT_ARCH}" CACHE INTERNAL "Its target architecture")
    unset(_dd_prompt_vs)
    unset(_dd_cl_or_none)
    return()
  endif()
  # A build folder configured in a developer prompt has cl's full path cached, and a plain shell has
  # no INCLUDE or LIB for it: every compile would fail with C1083. Set up the environment of the
  # Visual Studio that the prompt used, with the same toolset version and architectures, as
  # recorded above; for a folder configured before that was recorded, as read from cl's path.
  set(_dd_vs "")
  set(_dd_toolset "")
  set(_dd_host "")
  set(_dd_target "")
  if(NOT DEFINED ENV{INCLUDE})
    if(_dd_cl_or_none AND DIADRAW_MSVC_PROMPT_VS
       AND EXISTS "${DIADRAW_MSVC_PROMPT_VS}/Common7/Tools/VsDevCmd.bat")
      set(_dd_vs "${DIADRAW_MSVC_PROMPT_VS}")
      set(_dd_toolset "${DIADRAW_MSVC_PROMPT_TOOLSET}")
      set(_dd_host "${DIADRAW_MSVC_PROMPT_HOST}")
      set(_dd_target "${DIADRAW_MSVC_PROMPT_TARGET}")
    else()
      file(TO_CMAKE_PATH "${CMAKE_CXX_COMPILER}" _dd_cl)
      # Two if()s: arguments are expanded before MATCHES runs, so CMAKE_MATCH_<n> cannot be used in
      # the same if().
      if(_dd_cl MATCHES "^(.+)/VC/Tools/MSVC/([0-9]+\\.[0-9]+\\.[0-9]+)/bin/[Hh][Oo][Ss][Tt]([^/]+)/([^/]+)/[Cc][Ll]\\.[Ee][Xx][Ee]$")
        if(EXISTS "${_dd_cl}" AND EXISTS "${CMAKE_MATCH_1}/Common7/Tools/VsDevCmd.bat")
          set(_dd_vs "${CMAKE_MATCH_1}")
          set(_dd_toolset "${CMAKE_MATCH_2}")
          set(_dd_host "${CMAKE_MATCH_3}")
          set(_dd_target "${CMAKE_MATCH_4}")
        endif()
      endif()
      unset(_dd_cl)
    endif()
  endif()
  if(NOT _dd_vs)
    # A compiler named in CXX, CC or a cache entry is a choice: MinGW, clang, or MSVC by its full path
    # in a shell that has INCLUDE and LIB for it.
    # (The windows preset names cl for both, which is what this module finds.)
    if(DEFINED ENV{CXX} OR DEFINED ENV{CC} OR IS_ABSOLUTE "${CMAKE_CXX_COMPILER}"
       OR (CMAKE_C_COMPILER AND NOT CMAKE_C_COMPILER STREQUAL "cl"))
      return()
    endif()
    # Without a compiler named, only cl counts: a g++ that Strawberry Perl or MSYS2 put on PATH
    # would otherwise win over MSVC. A MinGW or clang build names its compiler (CXX, or
    # -DCMAKE_CXX_COMPILER), and is left as it is above or here.
    if(CMAKE_CXX_COMPILER)
      set(_dd_cxx_names "${CMAKE_CXX_COMPILER}")
    else()
      set(_dd_cxx_names cl)
    endif()
    find_program(_dd_cxx NAMES ${_dd_cxx_names} NO_CACHE NO_DEFAULT_PATH PATHS ENV PATH)
    if(_dd_cxx)
      unset(_dd_cxx)
      unset(_dd_cxx_names)
      return()
    endif()
    unset(_dd_cxx)
    unset(_dd_cxx_names)
  endif()

  # PROCESSOR_ARCHITEW6432 is set in a 32-bit process on a 64-bit Windows, and names the machine.
  if(DEFINED ENV{PROCESSOR_ARCHITEW6432})
    set(_dd_machine "$ENV{PROCESSOR_ARCHITEW6432}")
  else()
    set(_dd_machine "$ENV{PROCESSOR_ARCHITECTURE}")
  endif()
  if(_dd_machine STREQUAL "AMD64")
    set(_dd_arch amd64)
    set(_dd_component Microsoft.VisualStudio.Component.VC.Tools.x86.x64)
  elseif(_dd_machine STREQUAL "ARM64")
    set(_dd_arch arm64)
    set(_dd_component Microsoft.VisualStudio.Component.VC.Tools.ARM64)
  else()
    message(FATAL_ERROR "DiaDraw builds on x64 or ARM64 Windows; this machine is '${_dd_machine}'.")
  endif()
  set(_dd_host_arch ${_dd_arch})
  if(_dd_vs)
    # The prompt's architectures, as VsDevCmd.bat takes them (x64 is amd64 there).
    string(TOLOWER "${_dd_host}" _dd_host)
    string(TOLOWER "${_dd_target}" _dd_target)
    if(_dd_target STREQUAL "x86")
      message(FATAL_ERROR
        "This build folder was configured for 32-bit x86, which DiaDraw does not build for. "
        "Configure it again with `cmake --fresh`.")
    endif()
    foreach(_dd_kind IN ITEMS host target)
      if(_dd_${_dd_kind} STREQUAL "x64")
        set(_dd_${_dd_kind} amd64)
      endif()
    endforeach()
    if(_dd_target MATCHES "^(amd64|arm64)$")
      set(_dd_arch ${_dd_target})
    endif()
    if(_dd_host MATCHES "^(amd64|arm64|x86)$")
      set(_dd_host_arch ${_dd_host})
    endif()
    # A Visual Studio update removes the previous toolset; then its current one is used.
    if(_dd_toolset MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$"
       AND IS_DIRECTORY "${_dd_vs}/VC/Tools/MSVC/${_dd_toolset}")
      set(_dd_toolset " -vcvars_ver=${_dd_toolset}")
    else()
      set(_dd_toolset "")
    endif()
  endif()

  if(NOT _dd_vs)
    set(_dd_pf86 "ProgramFiles(x86)")
    set(_dd_vswhere "$ENV{${_dd_pf86}}/Microsoft Visual Studio/Installer/vswhere.exe")
    if(NOT EXISTS "${_dd_vswhere}")
      message(FATAL_ERROR
        "MSVC (cl) is not on PATH, and Visual Studio was not found (${_dd_vswhere} is missing). "
        "Install Visual Studio 2022 or newer, or its Build Tools, with the "
        "\"Desktop development with C++\" workload. To build with another compiler, set CXX and CC.")
    endif()
    # A released Visual Studio first; a preview only when no released one has the C++ tools. 17.5 is
    # the first to bundle CMake 3.25, which the presets need.
    foreach(_dd_prerelease IN ITEMS "" -prerelease)
      execute_process(
        COMMAND "${_dd_vswhere}" -latest ${_dd_prerelease} -products "*" -version "[17.5,)"
                -requires ${_dd_component} -property installationPath -utf8
        OUTPUT_VARIABLE _dd_vs OUTPUT_STRIP_TRAILING_WHITESPACE ENCODING UTF8)
      if(_dd_vs)
        break()
      endif()
    endforeach()
    if(NOT _dd_vs)
      message(FATAL_ERROR
        "MSVC (cl) is not on PATH, and no Visual Studio 2022 17.5 or newer has the C++ tools for "
        "${_dd_arch} (${_dd_component}). Add the \"Desktop development with C++\" workload in the "
        "Visual Studio Installer. To build with another compiler, set CXX and CC.")
    endif()
  endif()
  string(REGEX REPLACE "[\r\n].*" "" _dd_vs "${_dd_vs}")
  message(STATUS "Using the environment of ${_dd_vs} for MSVC (${_dd_arch}${_dd_toolset})")

  # VsDevCmd.bat sets the environment in a cmd.exe; a CMake script run in that same cmd.exe writes
  # it out as a CMake file. Bracket arguments keep the values' semicolons and backslashes as they are.
  set(_dd_dir "${CMAKE_BINARY_DIR}/CMakeFiles/diadraw-msvc-env")
  file(MAKE_DIRECTORY "${_dd_dir}")
  file(WRITE "${_dd_dir}/dump.cmake" [=[
set(out "")
foreach(name IN ITEMS PATH INCLUDE LIB LIBPATH)
  string(APPEND out "set(_dd_env_${name} [==[$ENV{${name}}]==])\n")
endforeach()
file(WRITE "$ENV{DD_MSVC_OUT}" "${out}")
]=])
  # The paths go through the environment, which holds them as wide strings, so the batch file stays
  # ASCII: cmd.exe reads its lines in the console's code page, which would garble a user name like
  # Jürgen in the build folder's path, and expands a % in them.
  file(TO_NATIVE_PATH "${_dd_vs}/Common7/Tools/VsDevCmd.bat" _dd_native)
  set(ENV{DD_MSVC_DEVCMD} "${_dd_native}")
  file(TO_NATIVE_PATH "${CMAKE_COMMAND}" _dd_native)
  set(ENV{DD_MSVC_CMAKE} "${_dd_native}")
  file(TO_NATIVE_PATH "${_dd_dir}/dump.cmake" _dd_native)
  set(ENV{DD_MSVC_DUMP} "${_dd_native}")
  set(ENV{DD_MSVC_OUT} "${_dd_dir}/env.cmake")
  file(REMOVE "${_dd_dir}/env.cmake")
  # -startdir=none: VsDevCmd.bat would otherwise change to VSCMD_START_DIR when that is set.
  file(WRITE "${_dd_dir}/env.bat"
    "@echo off\r\n"
    "call \"%DD_MSVC_DEVCMD%\" -arch=${_dd_arch} -host_arch=${_dd_host_arch}${_dd_toolset} -startdir=none -no_logo\r\n"
    "if errorlevel 1 exit /b 1\r\n"
    "\"%DD_MSVC_CMAKE%\" -P \"%DD_MSVC_DUMP%\"\r\n")
  file(TO_NATIVE_PATH "${_dd_dir}/env.bat" _dd_bat)
  # "call" first, so cmd.exe does not strip the quotes around a path with spaces or parentheses.
  execute_process(COMMAND cmd.exe /d /v:off /c call "${_dd_bat}"
                  RESULT_VARIABLE _dd_result OUTPUT_VARIABLE _dd_log ERROR_VARIABLE _dd_log)
  foreach(_dd_name IN ITEMS DEVCMD CMAKE DUMP OUT)
    unset(ENV{DD_MSVC_${_dd_name}})
  endforeach()
  if(EXISTS "${_dd_dir}/env.cmake")
    include("${_dd_dir}/env.cmake")
  endif()
  if(NOT _dd_result EQUAL 0 OR NOT _dd_env_INCLUDE OR NOT _dd_env_LIB)
    message(FATAL_ERROR "Setting up the environment of ${_dd_vs} with VsDevCmd.bat failed:\n${_dd_log}")
  endif()

  foreach(_dd_name IN ITEMS PATH INCLUDE LIB LIBPATH)
    set(DIADRAW_MSVC_ENV_${_dd_name} "${_dd_env_${_dd_name}}"
        CACHE INTERNAL "${_dd_name} of the Visual Studio developer environment (MSVCEnvironment.cmake)")
    unset(_dd_env_${_dd_name})
  endforeach()
  foreach(_dd_var IN ITEMS _dd_machine _dd_arch _dd_component _dd_pf86 _dd_vswhere _dd_prerelease
                           _dd_vs _dd_toolset _dd_host _dd_target _dd_host_arch _dd_kind
                           _dd_dir _dd_native _dd_bat _dd_result
                           _dd_log _dd_name)
    unset(${_dd_var})
  endforeach()
endif()

# Every configure, the first one too: this process's environment, for project()'s compiler checks
# and later try_compile()s, and the include and library paths for the build.
foreach(_dd_name IN ITEMS PATH INCLUDE LIB LIBPATH)
  set(ENV{${_dd_name}} "${DIADRAW_MSVC_ENV_${_dd_name}}")
endforeach()
set(ENV{DIADRAW_MSVC_ENV_LOADED} "${CMAKE_BINARY_DIR}")
file(TO_CMAKE_PATH "${DIADRAW_MSVC_ENV_INCLUDE}" _dd_include)
foreach(_dd_lang IN ITEMS C CXX RC)
  set(CMAKE_${_dd_lang}_STANDARD_INCLUDE_DIRECTORIES ${_dd_include})
endforeach()
# Library paths as link options of this directory, which every target below it inherits, rather
# than seeding CMAKE_*_LINKER_FLAGS, which a -D or a driver such as cmake-js would replace.
file(TO_CMAKE_PATH "${DIADRAW_MSVC_ENV_LIB}" _dd_lib)
foreach(_dd_dir IN LISTS _dd_lib)
  if(_dd_dir)
    add_link_options("/LIBPATH:${_dd_dir}")
  endif()
endforeach()
# The standard include directories are compiled as external headers (/external:I, /external:W0);
# still report warnings in their templates that DiaDraw instantiates, as a developer prompt does.
add_compile_options("$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/external:templates->")
unset(_dd_cl_or_none)
foreach(_dd_var IN ITEMS _dd_name _dd_include _dd_lang _dd_lib _dd_dir)
  unset(${_dd_var})
endforeach()
