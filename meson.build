# Beware: we'll probably do some awful stuff because we want to control compiler features for the default builds.

# use as
# `meson setup build`
# `meson compile -C build`
# For debugging, the recommended config is
# `meson setup --reconfigure --buildtype debugoptimized -Doptimization=g build`

# NOTE: default_options are applied when setting up the project.
#       Changing them here later does nothing, not even with --reconfigure. Use rm -r instead.
#       See https://github.com/mesonbuild/meson/issues/2193

# NOTE: meson may use ccache. To clear ccache, run ccache -C

# NOTE: we actually compile the .c files as cpp, but meson requires us to specify 'c' anyway.

# For Emscripten (WASM):
# `meson setup build/wasm --cross-file emscripten.ini -Dwerror=false -Dauto-lto=false`
# `ninja -C build/wasm`

project(
    'PopTracker',
    ['cpp', 'c'],
    version : '0.36.0',
    default_options : [
        'warning_level=2',  # We don't want pedantic. We target specific compilers.
        'cpp_std=c++1z',
        'werror=true',
        'buildtype=release',  # mirror old Makefile behavior: default to release
    ],
    license : 'GPL-3.0-only',
    # license_files : [  # requires meson_version : '>=1.1.0'
    #    'LICENSE',
    #    'PLUGIN LICENSE ADDENDUM.md',
    #    'asset-licenses.txt',
    # ],
    meson_version : '>=0.60.0',
)

# TODO: Makefile feature parity:
# TODO:   build common_src only once (into shared dependency?) when possible

# TODO: New stuff
# TODO:   -Wshadow, -Wconversion
# TODO:   ccache in CI?
# TODO:   -ftrapv in fuzzer?
# TODO:   switch to meson dist for _full-source.tar.xz?
# TODO:   use f-strings everywhere

static_exe = false  # TODO: add a build option?
use_boost_filesystem = false  # TODO: add a build option?
build_type = get_option('buildtype')
override_options = []
cpp_compiler = meson.get_compiler('cpp')
is_emscripten = host_machine.system() == 'emscripten'
linker = cpp_compiler.get_linker_id()
if linker not in ['ld.bfd', 'ld.gold', 'ld64', 'ld.wasm'] and not linker.endswith('.lld')
    message('Using unsupported linker: @0@'.format(linker))  # some features may not work
endif

common_src = []
common_include_dirs = []

# defines

add_project_arguments('-DASIO_STANDALONE', '-DASIO_HEADER_ONLY', language : ['c', 'cpp', 'objcpp'])
add_project_arguments('-DJSON_HAS_CPP_17', language : ['c', 'cpp', 'objcpp'])  # Ignore detection. 17 (or 1z) required.
add_project_arguments('-DLUA_CPP', language : ['c', 'cpp', 'objcpp'])  # We compile lua as CPP instead of C.

# strip dead code

add_project_arguments('-ffunction-sections', '-fdata-sections', language: ['c', 'cpp', 'objcpp'])
if not is_emscripten
    add_project_link_arguments(
        cpp_compiler.get_supported_link_arguments('-Wl,-dead_strip', '-Wl,--gc-sections'),
        language : ['c', 'cpp', 'objcpp'],
    )
endif

# hardening

if not is_emscripten
    add_project_arguments(
        '-fno-common',
        '-fstack-protector-strong',
        '-fpic',
        '-fPIE',
        language : ['c', 'cpp', 'objcpp'],
    )
    add_project_arguments(
        cpp_compiler.get_supported_arguments('-fstack-clash-protection'),
        language: ['c', 'cpp', 'objcpp'],
    )
    add_project_link_arguments(
        '-fstack-protector-strong',
        language : ['c', 'cpp', 'objcpp'],
    )
endif

# disable some warnings to allow -Werror
# TODO: fix those warnings if possible

add_project_arguments(
    '-Wno-unused-function',
    '-Wnon-virtual-dtor',
    '-Wno-deprecated-declarations',
    '-Wno-null-pointer-subtraction',
    '-Wno-shift-count-overflow',
    language : 'cpp',
)
if not is_emscripten
    add_project_link_arguments(
        '-Wno-stringop-overflow',  # false positives with GCC in lua and fmt
        '-Wno-odr',  # unsure if ODR violations are real or not
        '-Wno-lto-type-mismatch',  # as above
        language : ['c', 'cpp', 'objcpp'],
    )
endif

# optimizations

if build_type == 'debug' or build_type == 'debugoptimized'
    # improve debugging experience
    add_project_arguments(
        '-fno-omit-frame-pointer',
        '-DLUA_USE_APICHECK',
        '-DLUAI_ASSERT',
        language : ['c', 'cpp', 'objcpp'],
    )
    add_project_link_arguments(
        '-fno-omit-frame-pointer',
        language : ['c', 'cpp', 'objcpp'],
    )
else
    # remove debug-only code and symbols
    override_options += ['b_ndebug=true', 'strip=true']
endif

if build_type == 'release'
    # force -O2 for release builds, matching old Makefile
    optimization_level = '2'
    override_options += ['optimization=2']
else
    # otherwise use default from build type or options
    optimization_level = get_option('optimization')
endif

if build_type != 'debug'
    # performance-concious build type
    if get_option('auto-lto')
        override_options += ['b_lto=true']
        # It looks like b_lto=true does not add optimization level to the linker, so we do it ourselves.
        # FIXME: are we missing a setup option or is this a bug?
        if optimization_level in ['1', '2', '3', 'g', 's', 'z']
            add_project_link_arguments('-O' + optimization_level, language : ['c', 'cpp', 'objcpp'])
        endif
    endif
endif

# figure out the base version a.b.c and the extra, which is either empty, -something or +something

version_full = meson.project_version()
version_parts_dash = version_full.split('-')
version_parts_plus = version_full.split('+')
assert(version_parts_dash.length() < 3 and version_parts_plus.length() < 3, 'Expected at most 1 - and 1 + in version')
if version_parts_dash.length() == 1 and version_parts_plus.length() == 1
    # version has neither - nor +
    version_no_extra = version_full
    version_extra = ''
    version_prerelease_flag = '0'
elif version_parts_plus.length() == 1 or version_parts_plus[0].startswith(version_parts_dash[0])
    # version has - after numbers
    version_no_extra = version_parts_dash[0]
    version_extra = '-' + version_parts_dash[1]
    version_prerelease_flag = '1'
elif version_parts_dash.length() == 1 or version_parts_dash[0].startswith(version_parts_plus[0])
    # version has + after numbers
    version_no_extra = version_parts_plus[0]
    version_extra = '+' + version_parts_plus[1]
    version_prerelease_flag = '0'
else
    assert(false, 'Should be unreachable')
endif
version_number_parts = version_no_extra.split('.')
assert(version_number_parts.length() == 3, 'Expected version to be a.b.c[-pre][+patch], found @0@'.format(version_full))

# write version.h

version_data = configuration_data()
version_data.set('VERSION_MAJOR', version_number_parts[0])
version_data.set('VERSION_MINOR', version_number_parts[1])
version_data.set('VERSION_REVISION', version_number_parts[2])
version_data.set('VERSION_EXTRA', version_extra)
version_data.set('VERSION_PRERELEASE_FLAG', version_prerelease_flag)
versions_h = configure_file(
    input : 'src/version.h.in',
    output : 'version.h',
    configuration : version_data,
    install : false,
)
common_include_dirs += [include_directories('.')]
# vcs_tag cannot be in version.h because generation would run in parallel to compilation
version_cpp = vcs_tag(input : 'src/version.cpp.in', output : 'version.cpp', fallback : 'dev')
# TODO: set VCS_TAG to an empty string when clean and HEAD is a release tag
common_src += [version_cpp]

# platform and architecture specific configuration

if host_machine.system() == 'windows'
    add_project_arguments('-D_WIN32_WINNT=0x0601', '-DWIN32_LEAN_AND_MEAN', language : ['c', 'cpp', 'objcpp'])
    add_project_link_arguments(
        '-mwindows',
        '-Wl,--dynamicbase',
        '-Wl,--high-entropy-va',
        '-Wl,--nxcompat',
        language: ['c', 'cpp', 'objcpp'],
    )
    static_exe = true
    if meson.version().version_compare('>=1.3.0')
        if not cpp_compiler.has_define('_WIN32')
            message('Using wrong compiler for win32? _WIN32 is undefined.')
        endif
    endif
elif host_machine.system() == 'darwin'
    # Use `brew link --overwrite openssl@...` to use a specific OpenSSL version.
    brew_prefix = run_command('brew', '--prefix', check : true).stdout().strip()
    message(f'Using brew prefix: @brew_prefix@')
    deplyment_target = get_option('macos-deplyment-target')
    message(f'Using macosx-version-min=@deplyment_target@')
    if get_option('werror')
        message(f'Disabling werror for linker')
        override_options += ['werror=false']
        add_project_arguments(f'-Werror', language : ['c', 'cpp', 'objcpp'])
    endif
    add_project_arguments(f'-mmacosx-version-min=@deplyment_target@', language : ['c', 'cpp', 'objcpp'])
    add_project_link_arguments(
        f'-mmacosx-version-min=@deplyment_target@',
        '-v',
        language : ['c', 'cpp', 'objcpp']
    )
    if deplyment_target.version_compare('<10.15')
        use_boost_filesystem = true
    endif
elif is_emscripten
    em_port_flags = [
        '-fexceptions',
        '-sUSE_SDL=2',
        '-sUSE_SDL_IMAGE=2',
        '-sSDL2_IMAGE_FORMATS=["png","jpg"]',
        '-sUSE_SDL_TTF=2',
        '-sUSE_ZLIB=1',
    ]
    add_project_arguments(em_port_flags, language : ['c', 'cpp'])
    add_project_link_arguments(em_port_flags, language : ['c', 'cpp'])
endif

if static_exe
    add_project_link_arguments('-static', '-static-pie', language : ['c', 'cpp', 'objcpp'])
endif

if use_boost_filesystem
    message('Using boost::filesystem')
    add_project_arguments('-DNO_STD_FILESYSTEM', language : ['c', 'cpp', 'objcpp'])
    add_project_link_arguments('-lboost_filesystem', language : ['c', 'cpp', 'objcpp'])
endif

# source files

subdir('src')  # populates common_src
subdir('lib')
# get definitions of in-tree dependencies (lua_dep, sltbench_dep),
# lib sources compiled as part of the executable (embed_lib_src),
# and add libraries to common_include_dirs.

# system dependencies

if is_emscripten
    common_deps = [lua_dep]
else
    zlib_dep = dependency('zlib', static : static_exe)
    ssl_dep = dependency('openssl', static : static_exe)

    # TODO: use wrap/subproject if not found via pkg-config (or just always use wrap)?
    sdl_dep = dependency('sdl2', static : static_exe, required : false)
    if not sdl_dep.found()
        sdl_dep = []
        if host_machine.system() == 'windows'
            sdl_dep += [
                cpp_compiler.find_library('mingw32'),
                cpp_compiler.find_library('SDL2main'),
            ]
        endif
        sdl_dep += [cpp_compiler.find_library('SDL2', required : true)]
    endif

    # TODO: use wrap/subproject if not found via pkg-config (or just always use wrap)?
    sdl_ttf_dep = dependency('SDL2_ttf', static : static_exe, required : false)
    if not sdl_ttf_dep.found()
        sdl_ttf_dep = [cpp_compiler.find_library('SDL2_ttf', required : true)]
        if host_machine.system() == 'windows'
            sdl_ttf_dep += [cpp_compiler.find_library('rpcrt4')]
        endif
    endif

    # TODO: use wrap/subproject if not found via pkg-config (or just always use wrap)?
    sdl_image_dep = dependency('SDL2_image', static : static_exe, required : false)
    if not sdl_image_dep.found()
        sdl_image_dep = [cpp_compiler.find_library('SDL2_image', required : true)]
        if static_exe
            # NOTE: default SDL2_image links webp, but webp libdir might differ for static builds.
            sdl_image_dep += [
                cpp_compiler.find_library('webpdemux'),
                cpp_compiler.find_library('webp'),
            ]
        endif
    endif

    thread_dep = dependency('threads')

    common_deps = [lua_dep, zlib_dep, ssl_dep, sdl_dep, sdl_ttf_dep, sdl_image_dep, thread_dep]

    # platform-specific dependencies

    if host_machine.system() == 'windows'
        wsock_dep = cpp_compiler.find_library('wsock32', required : true)
        ws2_dep = cpp_compiler.find_library('ws2_32', required : true)
        crypt_dep = cpp_compiler.find_library('crypt32', required : true)
        common_deps += [wsock_dep, ws2_dep, crypt_dep]
    endif

    if host_machine.system() == 'darwin'
        common_deps += dependency('appleframeworks', modules: ['AppKit', 'UniformTypeIdentifiers'])
    endif
endif

# main executable

main_exe_name = meson.project_name().to_lower()
main_exe_description = meson.project_name()

main_exe_src = common_src + embed_lib_src + files([
    'src/main.cpp',
    'src/app.cpp',
])

main_exe_include_dirs = common_include_dirs

main_exe_link_args = []

if is_emscripten
    main_exe_link_args += [
        '-sALLOW_MEMORY_GROWTH=1',
        '-sSTACK_SIZE=1048576',
        '-sEXPORTED_RUNTIME_METHODS=["ccall","FS","IDBFS"]',
        '-lembind',
        '-lwebsocket.js',
        '-lidbfs.js',
        '--preload-file', meson.current_source_dir() / 'assets@/assets',
    ]
endif

if host_machine.system() == 'windows'
    windows = import('windows')

    main_exe_manifest = configure_file(
        input : 'win32/exe.manifest.template.xml',
        output : 'poptracker.exe.manifest',
        configuration :  configuration_data({
            'VERSION' : version_no_extra + '.0',
            'NAME' : main_exe_name,
            'DESCRIPTION' : main_exe_description,
        }),
    )

    if meson.version().version_compare('>=1.4.0')
        app_rc_args = ['-DMANIFEST_PATH="@0@"'.format(main_exe_manifest.full_path()) ]
    else
        app_rc_args = ['-DMANIFEST_PATH="@0@"'.format(main_exe_manifest) ]
    endif
    main_exe_res = windows.compile_resources(
        files('src/app.rc'),
        args : app_rc_args,
        depend_files : files(
            'src/version.h.in',
            'assets/icon.ico',
        ) + main_exe_manifest,
        include_directories : include_directories('.'),
    )

    main_exe_src += main_exe_res
endif

main_exe = executable(
    main_exe_name,
    sources : main_exe_src,
    dependencies : common_deps,
    include_directories : main_exe_include_dirs,
    link_args : main_exe_link_args,
    override_options : override_options,
    win_subsystem: 'windows',
    install: true,
)

# data

# on macOS, assets need to be next to the executable, and Meson installation is not used.

# We do not use Meson install for macOS, so resources_dir = data_dir.

orig_data_dir = get_option('datadir')
if orig_data_dir.endswith('/share') or orig_data_dir == 'share'
    # assume datadir is shared/unix-like and append app name
    data_dir = orig_data_dir / 'poptracker'
    install_data(files('assets/icon512.png'), rename : ['poptracker.png'], install_dir : orig_data_dir / 'icons')
    # and the .desktop file if this is a supported non-WASM platform
    if host_machine.system() not in ['darwin', 'windows', 'emscripten']
        install_data(files('linux/poptracker.desktop'), install_dir : orig_data_dir / 'applications')
    endif
else
    # otherwise assume we package the app in a portable way
    data_dir = orig_data_dir
endif

# TODO: allow everything in resources_dir on macOS, similar to /share/poptracker on Linux.
resources_dir = data_dir

install_data('LICENSE', install_dir : data_dir)
install_data('CHANGELOG.md', install_dir : data_dir)
install_data('README.md', install_dir : data_dir)
install_data('CREDITS.md', install_dir : data_dir)
install_subdir('assets', install_dir : data_dir)
install_subdir('schema', install_dir : resources_dir)
install_subdir('api', install_dir : resources_dir)
install_subdir('key', install_dir : resources_dir)
install_emptydir(data_dir / 'packs')

# run, benchmarks, and tests

# Native-only targets: WASM builds do not use these executable run and test targets.
if not is_emscripten
    # run with `meson compile -C build run`
    # This is for running from a terminal, not from an IDE.
    # For an IDE, configure the run options to use main_exe (poptracker).
    run_target(
        'run',
        command : [files('scripts/run.sh'), main_exe],
    )

    # run benchmarks with `meson test --benchmark -v -C build`
    subdir('bench')

    # run tests with `meson test -C build`
    subdir('test')

    test(
        'version',
        main_exe,
        args : '--version',  # TODO: check that output matches the project version
        workdir : meson.current_source_dir() + '/..',
    )

    # list-packs exercises HTTP repository handling.
    test(
        'list-packs',
        main_exe,
        args : '--list-packs',
        workdir : meson.current_source_dir() + '/..',
    )

    if host_machine.system() == 'windows'
        # try to print VersionInfo
        powershell = find_program('powershell', required : false)
        if powershell.found()
            if meson.version().version_compare('>=1.4.0')
                main_exe_path = main_exe.full_path()
            else
                main_exe_path = 'poptracker.exe'
            endif
            test(
                'VersionInfo',
                powershell,
                args : [
                    '-NoLogo',
                    '-NoProfile',
                    '-Command',
                    f'(Get-Item -Path "@main_exe_path@").VersionInfo | Format-List -Force',
                ],
                depends : main_exe,
                timeout : 60,
            )
        endif
    endif
endif

# update cacert
# run with `meson compile -C build update-cacert` or run the script directly

run_target(
    'update-cacert',
    command : files('scripts/update-cacert.sh'),
)

# docs
# doc/commandline.txt can be generated by running main_exe --help and swapping out the printed exe name
# run with `meson compile -C build commandline` or run the script directly

if not is_emscripten
    run_target(
        'commandline',
        command : [files('scripts/update-commandline.sh'), main_exe],
        depends : main_exe,
    )
endif

# packaging
# run with `meson compile -C build package` or run the script directly

if host_machine.system() == 'windows'
    run_target(
        'package',
        command : [files('win32/package.sh'), '@BUILD_ROOT@'],
    )
elif host_machine.system() == 'darwin'
    run_target(
        'appbundle',
        command : [
            files('macosx/bundle_macosx_app.sh'),
            '--version=@0@'.format(version_full),
            '--deployment-target=@0@'.format(get_option('macos-deplyment-target')),
            main_exe,
        ],
    )
    run_target(
        'package',
        command : [files('macosx/package.sh'), '@BUILD_ROOT@'],
    )
elif not is_emscripten
    run_target(
        'package',
        command : [files('linux/package.sh'), '@BUILD_ROOT@'],
    )
endif