[[gnu::visibility("hidden")]] int mid_static_value();

int main() { return mid_static_value() == 42 ? 0 : 1; }
