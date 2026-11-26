# Runs one sample benchmark program and writes its JSON output as a test fixture.
# cmake -D SAMPLE_EXECUTABLE=<exe> -D FIXTURE_FILE=<json> -D MIN_TIME=<0.1s> -D COMPILER_DESCRIPTION=<text>
#       -P WriteFixture.cmake
foreach(required_variable SAMPLE_EXECUTABLE FIXTURE_FILE MIN_TIME COMPILER_DESCRIPTION)
    if(NOT DEFINED ${required_variable})
        message(FATAL_ERROR "WriteFixture.cmake: ${required_variable} is not set")
    endif()
endforeach()

message(STATUS "Writing ${FIXTURE_FILE}")
execute_process(
    COMMAND "${SAMPLE_EXECUTABLE}"
        "--benchmark_out=${FIXTURE_FILE}"
        "--benchmark_out_format=json"
        "--benchmark_min_time=${MIN_TIME}"
        "--benchmark_context=compiler=${COMPILER_DESCRIPTION}"
    RESULT_VARIABLE sample_exit_code
)
if(NOT sample_exit_code EQUAL 0)
    message(FATAL_ERROR "${SAMPLE_EXECUTABLE} failed with exit code ${sample_exit_code}")
endif()

file(READ "${FIXTURE_FILE}" fixture_text)

# The fixtures are committed: replace the machine name and the local path of the executable.
# Line endings are left to .gitattributes, which stores the files with LF.
get_filename_component(executable_name "${SAMPLE_EXECUTABLE}" NAME)
string(REGEX REPLACE "\"host_name\": \"[^\"]*\"" "\"host_name\": \"fixture-host\"" fixture_text "${fixture_text}")
string(REGEX REPLACE "\"executable\": \"[^\"]*\"" "\"executable\": \"${executable_name}\"" fixture_text "${fixture_text}")

file(WRITE "${FIXTURE_FILE}" "${fixture_text}")
