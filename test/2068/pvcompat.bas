#! zmakebas -a 10 -n pvcompat
10 CLEAR 32767
20 PRINT "PicoVideo compatibility test": PRINT "Loading the code..."
30 LOAD "" CODE 49152
40 RANDOMIZE USR 49152
50 PRINT "Back in BASIC: test done."
