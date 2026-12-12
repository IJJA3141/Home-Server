#include "../asio/asio.hpp"
#include "../asio/tcp/tcp.hpp"
#include "../common/logger.hpp"
#include "../common/uuid.hpp"
#include "client.hpp"

#include <netinet/in.h>
#include <string>
#include <unordered_map>
#include <unordered_set>

task accept(const asio::tcp::Acceptor& acceptor, std::unordered_set<Client, TransparentHash>& pool)
{
  auto log = Logger::get("tcp acceptor loop");

  while (true)
  {
    std::expected<asio::tcp::Socket, asio::Error> socket = co_await acceptor.async_accept();

    if (!socket)
    {
      // TODO log right error;
      switch (socket.error())
      {
      case asio::Error::none:
      case asio::Error::eof:
      case asio::Error::invalid_argument:
      case asio::Error::socket_event:
      case asio::Error::system_error:
      case asio::Error::buffer_full:
      case asio::Error::closed:
      case asio::Error::unknown:
      default:
        log.error("unknown error");
        break;
      }
    }
    else
    {
      Uuid uuid = Uuid::generate();
      while (pool.contains(uuid))
      {
        log.warn("(uuid={}) was generated multiple times", uuid);
        uuid = Uuid::generate();
      }

      pool.emplace(std::pair<Uuid, Client>{uuid, {uuid, std::move(socket.value()), {}}});
    }
  }
}

int main(void)
{
  asio::Executor executor;
  asio::Reactor reactor(5);

  std::unordered_map<Uuid, Client> map;

  asio::tcp::Acceptor tcp_acceptor(&executor, &reactor, INADDR_LOOPBACK, 80, 5);

  auto a = accept(tcp_acceptor, map);

  while (true)
  {
    reactor.run();
    executor.run();

    if (a.done())
      ;
    for (auto& [_, m] : map)
    {
      for (auto& t : m.tasks)
      {
        if (t.done())
          ;
      }
    }
  }
}
