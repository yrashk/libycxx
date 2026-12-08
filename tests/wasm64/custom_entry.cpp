extern "C" __attribute__((export_name("my_entry"))) void my_entry() {}
extern "C" __attribute__((export_name("ping"))) int ping() { return 77; }
