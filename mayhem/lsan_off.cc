// Leak detection is off for every fuzz binary (docs: leaks are not the bug class this fleet fuzzes for).
extern "C" int __lsan_is_turned_off() { return 1; }
