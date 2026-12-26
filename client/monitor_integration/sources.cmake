set(MONITOR_INTEGRATION_HEADERS
    ${CMAKE_CURRENT_LIST_DIR}/monitorResponseParser.h
    ${CMAKE_CURRENT_LIST_DIR}/monitorSshParser.h
    ${CMAKE_CURRENT_LIST_DIR}/monitorSshCollector.h
    ${CMAKE_CURRENT_LIST_DIR}/monitorAppStore.h
    ${CMAKE_CURRENT_LIST_DIR}/monitorClient.h
)

set(MONITOR_INTEGRATION_SOURCES
    ${CMAKE_CURRENT_LIST_DIR}/monitorResponseParser.cpp
    ${CMAKE_CURRENT_LIST_DIR}/monitorSshParser.cpp
    ${CMAKE_CURRENT_LIST_DIR}/monitorSshCollector.cpp
    ${CMAKE_CURRENT_LIST_DIR}/monitorAppStore.cpp
    ${CMAKE_CURRENT_LIST_DIR}/monitorClient.cpp
)
