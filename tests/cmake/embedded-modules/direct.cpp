import std;

int main() {
  auto sch = std::execution::get_parallel_scheduler();
  auto r = std::this_thread::sync_wait(std::execution::schedule(sch) | std::execution::then([] { return 42; }));
  return (r && std::get<0>(*r) == 42) ? 0 : 1;
}
