# Runs at the start of cmake --install, before any files are copied.
#
# CMake creates directories according to the umask. If root has umask 027, they come out
# unreadable to others (drwxr-x---): ordinary users see neither the menu entry nor the icon, and
# plasmashell may keep re-reading the menu forever, loading the CPU.
# So we create the missing directories ourselves with mode 755, whatever the umask is.
set(root "$ENV{DESTDIR}")

# Unreadable directories that already exist: we do not change permissions of what is not ours
execute_process(COMMAND id -u OUTPUT_VARIABLE uid OUTPUT_STRIP_TRAILING_WHITESPACE)
set(closed "")

foreach(dir ${INSTALL_DIRS})
    if(NOT IS_ABSOLUTE "${dir}")
        set(dir "${CMAKE_INSTALL_PREFIX}/${dir}")
    endif()
    # go up from the directory to the first existing one
    set(missing "")
    set(d "${root}${dir}")
    while(NOT EXISTS "${d}")
        list(INSERT missing 0 "${d}")
        get_filename_component(d "${d}" DIRECTORY)
    endwhile()
    while(uid EQUAL 0 AND "${d}" MATCHES "/share(/|$)")
        execute_process(COMMAND find "${d}" -maxdepth 0 ! -perm -005 OUTPUT_VARIABLE bad OUTPUT_STRIP_TRAILING_WHITESPACE)
        if(bad)
            list(APPEND closed "${bad}")
        endif()
        get_filename_component(d "${d}" DIRECTORY)
    endwhile()
    list(APPEND create ${missing})
endforeach()

if(closed)
    list(REMOVE_DUPLICATES closed)
    string(REPLACE ";" "\n  " text "${closed}")
    message(FATAL_ERROR "Ordinary users cannot read these directories:\n  ${text}\n"
        "Nothing was installed. If they are left from a previous installation, remove them with\n"
        "  sudo cmake --build build --target uninstall\n"
        "or make them readable: sudo chmod 755 <directory>")
endif()

if(create)
    list(REMOVE_DUPLICATES create)
    foreach(d ${create})
        execute_process(COMMAND mkdir -m 755 "${d}" RESULT_VARIABLE failed)
        if(failed)
            message(FATAL_ERROR "Cannot create ${d}")
        endif()
    endforeach()
endif()
