# Проверяет, что кадр, собранный make_*, разбирается parse_* в те же поля.
# Отдельный исполняемый файл без Google Test: так конфигурация не качает ещё одну библиотеку.
add_executable(protocol_test protocol_test.cpp)
target_link_libraries(protocol_test PRIVATE agar_common)
