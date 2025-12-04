# /bin/sh
ASAN_OPTIONS=detect_leaks=1 LSAN_OPTIONS=suppressions=lsan.supp ./build-Debug/game05 --windowed -VV
