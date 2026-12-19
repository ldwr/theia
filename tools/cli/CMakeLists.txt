add_executable(theia_cli main.cpp)
target_link_libraries(theia_cli PRIVATE theia::engine)
theia_target_defaults(theia_cli)
