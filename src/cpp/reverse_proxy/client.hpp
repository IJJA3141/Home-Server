#include "../asio/tcp/tcp.hpp"
#include "../common/uuid.hpp"

#include <coroutine>
#include <unordered_set>

struct promise_type;

struct task : std::coroutine_handle<promise_type>
{
  using promise_type = promise_type;
  task(std::coroutine_handle<promise_type> h) : std::coroutine_handle<promise_type>(h) {};
};

struct promise_type
{
  auto initial_suspend() { return std::suspend_never{}; }
  auto final_suspend() noexcept { return std::suspend_always{}; }
  std::coroutine_handle<promise_type> get_return_object()
  {
    return std::coroutine_handle<promise_type>::from_promise(*this);
  }
  void unhandled_exception() { throw std::current_exception(); }
};

// on creation start's read actions
struct Client
{
  Uuid uuid;
  asio::tcp::Socket socket;
  std::unordered_set<std::coroutine_handle<promise_type>> tasks;

  auto write(std::span<const std::byte> buffer) { return this->socket.async_write(buffer); }
};

inline bool operator==(const Client& l, const Client& r) { return l.uuid == r.uuid; }
inline bool operator==(const Client& l, Uuid r) { return l.uuid == r; }
inline bool operator==(Uuid l, const Client& r) { return l == r.uuid; }

template <> struct std::hash<Client>
{
  using is_transparent = void;
  size_t operator()(const Client& client) const { return std::hash<Uuid>{}(client.uuid); }
  size_t operator()(Uuid uuid) const { return std::hash<Uuid>{}(uuid); }
};
