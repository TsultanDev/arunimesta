if(ARU_BUILD_UI)
    add_executable(aru_ui_tests
        "ui_tests.cpp"
    )

    target_link_libraries(aru_ui_tests PRIVATE aru_ui)

    add_test(NAME aru_ui_tests COMMAND aru_ui_tests)
endif()

if(ARU_BUILD_EDITOR)
    add_executable(aru_editor_tests
        "editor_tests.cpp"
    )

    target_link_libraries(aru_editor_tests PRIVATE aru_editor_lib aru_ui aru_core)

    add_test(NAME aru_editor_tests COMMAND aru_editor_tests)
endif()
