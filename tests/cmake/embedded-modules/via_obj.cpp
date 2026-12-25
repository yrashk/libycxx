[[gnu::visibility("hidden")]] int mid_obj_value();

int main() { return mid_obj_value() == 16 ? 0 : 1; }
