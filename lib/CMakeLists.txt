project(GTProxy-Library)

# The application links Conan LibreSSL. Do not also link a system OpenSSL.
set(HTTPLIB_USE_OPENSSL_IF_AVAILABLE OFF)
add_subdirectory(cpp-httplib)
add_subdirectory(enet)
