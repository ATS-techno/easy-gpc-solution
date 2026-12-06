# run_db_test.cmake - exercises the SQLite database layer through the JSON CLI.
# Creates a temporary database, stores a project, sequence items and a method,
# then reads them back and checks the contents.
set(DB "${CMAKE_CURRENT_BINARY_DIR}/gpcpp_db_test.db")
file(REMOVE "${DB}")

function(call_api request expect)
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/_db_req.json" "${request}")
    execute_process(COMMAND "${CLI}" --db "${DB}" "${CMAKE_CURRENT_BINARY_DIR}/_db_req.json"
                    OUTPUT_VARIABLE out RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "db call failed (${request}): ${out}")
    endif()
    if(NOT out MATCHES "${expect}")
        message(FATAL_ERROR "db call '${request}' -> expected ${expect}, got: ${out}")
    endif()
    # every answer must be valid JSON (catches unbalanced braces in the writer)
    string(STRIP "${out}" out_stripped)
    string(JSON jtype ERROR_VARIABLE jerr TYPE "${out_stripped}")
    if(NOT jerr STREQUAL "NOTFOUND" OR NOT jtype STREQUAL "OBJECT")
        message(FATAL_ERROR "invalid JSON in answer to '${request}': ${jerr}\n${out}")
    endif()
    set(DB_LAST "${out}" PARENT_SCOPE)
endfunction()

# 1) create a project
call_api("{\"cmd\":\"db_open\",\"path\":\"${DB}\"}" "\"ok\":true")
call_api("{\"cmd\":\"db_project_new\",\"id\":\"prj_test\",\"name\":\"GPC smoke project\",\"meta\":{\"note\":\"smoke\"}}" "\"id\":\"prj_")

# 2) store two sequence items
call_api("{\"cmd\":\"db_item_add\",\"project_id\":\"prj_test\",\"kind\":\"std\",\"name\":\"STD_MIX\",\"points\":[[4.0,0.1],[5.98,0.8],[8.03,0.7]]}" "\"npoints\":3")
call_api("{\"cmd\":\"db_item_add\",\"project_id\":\"prj_test\",\"kind\":\"unk\",\"name\":\"SAMPLE_1\",\"points\":[[4.0,0.05],[7.6,0.3],[10.8,0.1]]}" "\"npoints\":3")

# 3) list items
call_api("{\"cmd\":\"db_item_list\",\"project_id\":\"prj_test\"}" "STD_MIX")

# 4) store a method with standard points
call_api("{\"cmd\":\"db_method_save\",\"project_id\":\"prj_test\",\"name\":\"GPC_Method_1\",\"cal_type\":1,\"deg\":2,\"coef\":[9.8,-0.63,0.011],\"r\":0.998,\"r2\":0.997,\"points\":[[5.98,2000000],[8.03,120000],[10.01,20000],[13.4,2000]]}" "\"std_count\":4")

# 5) read the method back (with its points)
call_api("{\"cmd\":\"db_method_list\",\"project_id\":\"prj_test\"}" "GPC_Method_1")
call_api("{\"cmd\":\"db_method_get\",\"id\":\"none\"}" "\"ok\":false")

# 5b) saving the same method name again updates it instead of adding a copy
call_api("{\"cmd\":\"db_method_save\",\"project_id\":\"prj_test\",\"name\":\"GPC_Method_1\",\"cal_type\":1,\"deg\":2,\"coef\":[9.9,-0.64,0.012],\"r\":0.999,\"r2\":0.998,\"points\":[[5.98,2000000]]}" "\"updated\":true")
call_api("{\"cmd\":\"db_method_list\",\"project_id\":\"prj_test\"}" "9.9")
string(JSON n_methods ERROR_VARIABLE merr LENGTH "${DB_LAST}" methods)
if(NOT n_methods EQUAL 1)
    message(FATAL_ERROR "method upsert failed: ${DB_LAST}")
endif()

# 6) store a result and list it
call_api("{\"cmd\":\"db_result_save\",\"project_id\":\"prj_test\",\"method_id\":\"mth_x\",\"sample_name\":\"SAMPLE_1\",\"summary\":{\"Mn\":14212,\"Mw\":368431},\"rows\":[{\"kind\":\"peak\",\"data\":{\"tR\":7.6,\"Mw\":902478}}]}" "\"id\":\"res_")
call_api("{\"cmd\":\"db_result_list\",\"project_id\":\"prj_test\"}" "368431")

# 6b) delete the method -> it disappears from the list (and its points are gone)
call_api("{\"cmd\":\"db_method_del\",\"project_id\":\"prj_test\",\"name\":\"GPC_Method_1\"}" "\"deleted\":1")
call_api("{\"cmd\":\"db_method_list\",\"project_id\":\"prj_test\"}" "\"methods\":\\[\\]")

# 7) export the whole project
call_api("{\"cmd\":\"db_project_export\",\"project_id\":\"prj_test\"}" "\"items\"")

# 8) online backup: the copy must be a complete, independent database (WAL safe)
#    NOTE the CLI opens --db at startup, so verifying the backup needs its own
#    invocation pointed at the backup file (a "path" in the request is ignored
#    once the handle is open).
function(call_api_on dbpath request expect)
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/_db_req.json" "${request}")
    execute_process(COMMAND "${CLI}" --db "${dbpath}" "${CMAKE_CURRENT_BINARY_DIR}/_db_req.json"
                    OUTPUT_VARIABLE out RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "db call failed (${request}): ${out}")
    endif()
    if(NOT out MATCHES "${expect}")
        message(FATAL_ERROR "db call '${request}' -> expected ${expect}, got: ${out}")
    endif()
endfunction()

set(BAK "${CMAKE_CURRENT_BINARY_DIR}/gpcpp_db_test_backup.db")
file(REMOVE "${BAK}")
call_api("{\"cmd\":\"db_backup\",\"path\":\"${DB}\",\"to\":\"${BAK}\"}" "\"ok\":true")
if(NOT EXISTS "${BAK}")
    message(FATAL_ERROR "backup file was not created: ${BAK}")
endif()
file(SIZE "${BAK}" BAK_SIZE)
if(BAK_SIZE LESS 8192)
    message(FATAL_ERROR "backup file suspiciously small (${BAK_SIZE} bytes)")
endif()
message(STATUS "backup written: ${BAK_SIZE} bytes")

# the backup must be readable on its own and still hold the stored data
call_api_on("${BAK}" "{\"cmd\":\"db_project_export\",\"project_id\":\"prj_test\"}" "\"prj_test\"")
call_api_on("${BAK}" "{\"cmd\":\"db_item_list\",\"project_id\":\"prj_test\"}" "STD_MIX")
call_api_on("${BAK}" "{\"cmd\":\"db_method_list\",\"project_id\":\"prj_test\"}" "\"methods\"")
file(REMOVE "${BAK}")

file(REMOVE "${DB}")
message(STATUS "database layer OK")
