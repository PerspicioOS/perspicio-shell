find_package(Qt6 REQUIRED COMPONENTS Test)
find_program(DBUS_RUN_SESSION dbus-run-session REQUIRED)

# Cada teste roda num barramento D-Bus próprio, que também faz o papel do barramento do sistema, e com
# pastas de usuário temporárias: nada da máquina ou da sessão de quem compila é lido ou alterado.
function(shell_test name)
    add_executable(tst_${name} tst_${name}.cpp)
    target_include_directories(tst_${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(tst_${name} PRIVATE shellui Qt6::Test ${ARGN})
    if(name MATCHES "^(text|dock|security|qml|performance|optimization|launcher|power|lockscreen)$")
        add_test(NAME ${name} COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/isolated.sh local $<TARGET_FILE:tst_${name}>)
    else()
        add_test(NAME ${name} COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/isolated.sh ${DBUS_RUN_SESSION} $<TARGET_FILE:tst_${name}>)
    endif()
    set_tests_properties(${name} PROPERTIES TIMEOUT 60)
endfunction()

shell_test(text)
shell_test(apps)
shell_test(dock)
shell_test(notifications)
shell_test(system)
shell_test(network)
shell_test(tray)
shell_test(security)
shell_test(qml shelluiplugin)
shell_test(performance)
shell_test(optimization)
shell_test(launcher shelluiplugin)
shell_test(power shelluiplugin)
shell_test(lockscreen)
target_compile_definitions(tst_lockscreen PRIVATE LOCK_VIEW="${PROJECT_SOURCE_DIR}/lockscreen/contents/lockscreen/LockView.qml")

# Arquivos da sessão e regras do projeto
add_test(NAME static COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/static.sh ${PROJECT_SOURCE_DIR})
add_test(NAME session-safety COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/session-safety.sh ${PROJECT_SOURCE_DIR})
set_tests_properties(session-safety PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 20)

# Ferramenta do teste de integração (tests/integration/run.py), que usa um KWin de verdade
add_executable(shelltool EXCLUDE_FROM_ALL integration/shelltool.cpp)
target_link_libraries(shelltool PRIVATE Qt6::Gui Plasma::KWaylandClient)
