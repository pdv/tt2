file(WRITE simulator.in [=[(lane 1 param)
adc 0 4095
adc 4096 0
1234
+10
reset
quit
1
]=])
execute_process(COMMAND "${SIM}" INPUT_FILE simulator.in
    OUTPUT_VARIABLE screen ERROR_VARIABLE errors COMMAND_ERROR_IS_FATAL ANY)

if(NOT errors STREQUAL "use adc IN PARAM with two values from 0 to 4095\n")
    message(FATAL_ERROR "Unexpected simulator diagnostics: ${errors}")
endif()
string(REGEX MATCHALL "[0-9]+ ms   TR [^\n]+" states "${screen}")
list(JOIN states "\n" trace)
set(expected [=[0 ms   TR 4321 = 0000   DAC [0, 0, 0, 0]
0 ms   TR 4321 = 0000   DAC [0, 0, 0, 0]
0 ms   TR 4321 = 0000   DAC [0, 0, 0, 0]
0 ms   TR 4321 = 1111   DAC [2048, 819, 307, 1024]
10 ms   TR 4321 = 0000   DAC [2048, 819, 307, 1024]
10 ms   TR 4321 = 0000   DAC [0, 0, 0, 0]]=])
if(NOT trace STREQUAL expected)
    message(FATAL_ERROR "Unexpected simulator output:\n${screen}")
endif()
