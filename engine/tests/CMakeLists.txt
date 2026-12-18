add_executable(test_board test_board.cpp)
target_link_libraries(test_board chess_core)
add_test(NAME board_tests COMMAND test_board)

add_executable(test_search test_search.cpp)
target_link_libraries(test_search chess_core)
add_test(NAME search_tests COMMAND test_search)

add_executable(test_neural test_neural.cpp)
target_link_libraries(test_neural chess_core)
add_test(NAME neural_tests COMMAND test_neural)

add_executable(test_perft test_perft.cpp)
target_link_libraries(test_perft chess_core)
add_test(NAME perft_tests COMMAND test_perft)