#include "../../common/logger.hpp"
#include "tls.hpp"

#include <expected>
#include <openssl/err.h>
#include <openssl/ssl.h>

using namespace asio;
using namespace tls;

// TODO exceptions might be better as assertions

Acceptor::Acceptor(const std::filesystem::path& _cert, const std::filesystem::path& _key, Executor* executor,
                   Reactor* reactor, std::uint32_t addr, std::uint16_t port, std::size_t n)
    : tcp::Acceptor(executor, reactor, addr, port, n)
{
  auto log = Logger::get("TSL Server", [] { return ERR_error_string(ERR_get_error(), nullptr); });

  this->ctx_ = SSL_CTX_new(TLS_server_method());
  if (!this->ctx_)
  {
    log.crit("SSL context creation failed");
    throw std::runtime_error("SSL context creation failed");
  }

  int c = SSL_CTX_use_certificate_file(this->ctx_, _cert.c_str(), SSL_FILETYPE_PEM);
  if (c != 1)
  {
    SSL_CTX_free(this->ctx_);
    log.crit("ssl certificate loading {} failed", _cert);
    throw std::runtime_error("ssl certificate loading failed");
  }

  c = SSL_CTX_use_PrivateKey_file(this->ctx_, _key.c_str(), SSL_FILETYPE_PEM);
  if (c != 1)
  {
    SSL_CTX_free(this->ctx_);
    log.crit("ssl key {} loading failed", _key);
    throw std::runtime_error("ssl key loading failed");
  }

  c = SSL_CTX_check_private_key(this->ctx_);
  if (c != 1)
  {
    SSL_CTX_free(this->ctx_);
    log.crit("certificate {} doesn't match key {}", _cert, _key);
    throw std::runtime_error("certificate and key don't match");
  }

  log.info("creation successful, ready to listen");
}

Acceptor::~Acceptor() noexcept
{
  if (this->ctx_ != nullptr) SSL_CTX_free(this->ctx_);
}

Acceptor::Acceptor(Acceptor&& other) : tcp::Acceptor(std::move(other)), ctx_{other.ctx_}
{
  this->ctx_ = other.ctx_;
  return;
}

Acceptor& Acceptor::operator=(Acceptor&& other)
{
  tcp::Acceptor::operator=(std::move(other));
  if (this->ctx_ != nullptr) SSL_CTX_free(this->ctx_);
  this->ctx_ = other.ctx_;
  other.ctx_ = nullptr;
  return *this;
}

Awaitable<std::expected<Socket, Error>> Acceptor::async_accept() const
{
  return {this->fd_, this->executor_, Executor::Operation::read, std::unexpected(Error::none),
          [this](auto& value) {
            std::expected<tcp::Socket, Error> val = std::unexpected(Error::none);
            Executor::Operation op = this->accept(val);

            if (op == Executor::Operation::end)
            {
              if (val) value = Socket(std::move(val.value()), SSL_new(this->ctx_));
              else value = std::unexpected{val.error()};
            }

            return op;
          }};
}
