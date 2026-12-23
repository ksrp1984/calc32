# CPack creates the top directory of the package according to the umask;
# with umask 027 the package would contain an unreadable /usr.
execute_process(COMMAND find "${CPACK_TEMPORARY_INSTALL_DIRECTORY}" -type d -exec chmod 755 {} +)
