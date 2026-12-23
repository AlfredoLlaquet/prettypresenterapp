# The helper is independent of the desktop window and speaks the browser's native protocol.
add_executable(prettymusicbridge host.cpp channel.h)
target_link_libraries(prettymusicbridge PRIVATE Qt6::Core Qt6::Network)
target_compile_features(prettymusicbridge PRIVATE cxx_std_17)
