#include "../../common/assert.hpp"
#include "tls.hpp"

#include <openssl/err.h>
#include <openssl/ssl.h>

using namespace asio;
using namespace tls;

Awaitable<std::expected<Socket, Error>> Socket::async_connect(tcp::Socket&& tcp_socket, SSL_CTX* ssl_ctx)
{
  assert(ssl_ctx != nullptr);

  SSL* ssl = SSL_new(ssl_ctx);
  if (ssl == nullptr)
  {
    // handle error
    throw;
  }

  Socket tls_socket{std::move(tcp_socket), ssl};
  return {tls_socket.fd_, tls_socket.executor_, Executor::Operation::read, std::move(tls_socket), [](auto& value) {
            assert(value);
            Reactor::Events events = (*value->reactor_)[value->fd_];

            // conditions
            if (events.error)
            {
              value = std::unexpected{Error::system_error};
              return Executor::Operation::end;
            }
            else if (events.socket)
            {
              value = std::unexpected{Error::socket_event};
              return Executor::Operation::end;
            }

            int ret = SSL_connect(value->ssl_);

            if (ret == 0) value = std::unexpected{Error::closed};
            else switch (SSL_get_error(value->ssl_, ret))
              {
              case SSL_ERROR_NONE:
                break;

              case SSL_ERROR_WANT_READ:
                value->reactor_->reset_read(value->fd_);
                return Executor::Operation::pri_read;

              case SSL_ERROR_WANT_WRITE:
                value->reactor_->reset_write(value->fd_);
                return Executor::Operation::pri_write;

              default:
                value = std::unexpected{Error::unknown};
              }

            return Executor::Operation::end;
          }};
}

Socket::Socket(tcp::Socket&& socket, SSL* ssl) : SocketBase(std::move(socket)), ssl_{ssl}
{
  assert(ssl != nullptr);
  return;
}

Socket::~Socket() noexcept
{
  if (ssl_ != nullptr) SSL_free(this->ssl_);
  return;
}

Socket::Socket(Socket&& other) : SocketBase(std::move(other)), ssl_{other.ssl_}
{
  assert(other.ssl_ != nullptr);
  other.ssl_ = nullptr;
  return;
};

Socket& Socket::operator=(Socket&& other)
{
  assert(other.ssl_ != nullptr);
  SocketBase::operator=(std::move(other));
  SSL_free(this->ssl_);
  this->ssl_ = other.ssl_;
  other.ssl_ = nullptr;
  return *this;
};
