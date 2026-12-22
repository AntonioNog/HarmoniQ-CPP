#include "harmoniq/transport.hpp"

#include <netdb.h>
#include <openssl/err.h>
#include <openssl/ssl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <sstream>

#include "harmoniq/errors.hpp"

namespace harmoniq {
namespace {

struct Url {
  bool secure = true;
  std::string host;
  std::string port;
  std::string path;
};

Url parseUrl(const std::string& url) {
  Url out;
  std::string rest = url;
  if (rest.rfind("https://", 0) == 0) {
    out.secure = true;
    rest = rest.substr(8);
  } else if (rest.rfind("http://", 0) == 0) {
    out.secure = false;
    rest = rest.substr(7);
  } else {
    throw TransportError("la URL debe empezar con http:// o https://: " + url);
  }
  const auto slash = rest.find('/');
  std::string authority = slash == std::string::npos ? rest : rest.substr(0, slash);
  out.path = slash == std::string::npos ? "/" : rest.substr(slash);
  const auto colon = authority.rfind(':');
  if (colon != std::string::npos && authority.find(']') == std::string::npos) {
    out.host = authority.substr(0, colon);
    out.port = authority.substr(colon + 1);
  } else {
    out.host = authority;
    out.port = out.secure ? "443" : "80";
  }
  if (out.host.empty()) throw TransportError("la URL no trae servidor: " + url);
  return out;
}

std::string lower(std::string text) {
  std::transform(text.begin(), text.end(), text.begin(),
                 [](unsigned char ch) { return std::tolower(ch); });
  return text;
}

std::string trim(const std::string& text) {
  const auto first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) return {};
  const auto last = text.find_last_not_of(" \t\r\n");
  return text.substr(first, last - first + 1);
}

/** Socket que se cierra solo. */
class Socket {
 public:
  explicit Socket(int descriptor = -1) : descriptor_(descriptor) {}
  ~Socket() { if (descriptor_ >= 0) ::close(descriptor_); }
  Socket(const Socket&) = delete;
  Socket& operator=(const Socket&) = delete;

  int get() const { return descriptor_; }
  int release() {
    const int out = descriptor_;
    descriptor_ = -1;
    return out;
  }

 private:
  int descriptor_;
};

int connectTo(const std::string& host, const std::string& port, double timeoutSeconds) {
  addrinfo hints{};
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;
  addrinfo* resolved = nullptr;
  const int code = ::getaddrinfo(host.c_str(), port.c_str(), &hints, &resolved);
  if (code != 0) {
    throw TransportError("no se pudo resolver " + host + ": " + ::gai_strerror(code));
  }

  int descriptor = -1;
  for (addrinfo* entry = resolved; entry != nullptr; entry = entry->ai_next) {
    descriptor = ::socket(entry->ai_family, entry->ai_socktype, entry->ai_protocol);
    if (descriptor < 0) continue;
    timeval timeout{};
    timeout.tv_sec = static_cast<time_t>(timeoutSeconds);
    timeout.tv_usec = static_cast<suseconds_t>((timeoutSeconds - timeout.tv_sec) * 1e6);
    ::setsockopt(descriptor, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    ::setsockopt(descriptor, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    if (::connect(descriptor, entry->ai_addr, entry->ai_addrlen) == 0) break;
    ::close(descriptor);
    descriptor = -1;
  }
  ::freeaddrinfo(resolved);
  if (descriptor < 0) throw TransportError("no se pudo conectar con " + host + ":" + port);
  return descriptor;
}

std::string environment(const char* name) {
  const char* value = std::getenv(name);
  return value ? value : "";
}

/** Lee del socket o de la sesión TLS, lo que haya. */
class Stream {
 public:
  Stream(int descriptor, SSL* ssl) : descriptor_(descriptor), ssl_(ssl) {}

  long write(const char* data, std::size_t size) {
    if (ssl_) return SSL_write(ssl_, data, static_cast<int>(size));
    return ::send(descriptor_, data, size, 0);
  }

  long read(char* data, std::size_t size) {
    if (ssl_) return SSL_read(ssl_, data, static_cast<int>(size));
    return ::recv(descriptor_, data, size, 0);
  }

  void writeAll(const std::string& text) {
    std::size_t sent = 0;
    while (sent < text.size()) {
      const long written = write(text.data() + sent, text.size() - sent);
      if (written <= 0) throw TransportError("se cortó el envío de la solicitud");
      sent += static_cast<std::size_t>(written);
    }
  }

 private:
  int descriptor_;
  SSL* ssl_;
};

/** Devuelve true si se llegó al final del cuerpo. */
bool readMore(Stream& stream, std::string& buffer) {
  char chunk[16384];
  const long received = stream.read(chunk, sizeof(chunk));
  if (received > 0) {
    buffer.append(chunk, static_cast<std::size_t>(received));
    return false;
  }
  return true;
}

std::string decodeChunked(const std::string& body) {
  std::string out;
  std::size_t position = 0;
  while (position < body.size()) {
    const auto lineEnd = body.find("\r\n", position);
    if (lineEnd == std::string::npos) break;
    const std::string sizeText = body.substr(position, lineEnd - position);
    std::size_t size = 0;
    try {
      size = static_cast<std::size_t>(std::stoul(sizeText, nullptr, 16));
    } catch (const std::exception&) {
      break;
    }
    position = lineEnd + 2;
    if (size == 0) break;
    out.append(body, position, size);
    position += size + 2;
  }
  return out;
}

}  // namespace

struct OpenSSLTransport::State {
  SSL_CTX* context = nullptr;
};

OpenSSLTransport::OpenSSLTransport() : state_(std::make_unique<State>()) {
  static std::once_flag once;
  std::call_once(once, [] {
    SSL_library_init();
    SSL_load_error_strings();
  });
  state_->context = SSL_CTX_new(TLS_client_method());
  if (state_->context == nullptr) throw TransportError("no se pudo crear el contexto TLS");
  SSL_CTX_set_min_proto_version(state_->context, TLS1_2_VERSION);
  SSL_CTX_set_verify(state_->context, SSL_VERIFY_PEER, nullptr);
  if (SSL_CTX_set_default_verify_paths(state_->context) != 1) {
    SSL_CTX_free(state_->context);
    throw TransportError("no se encontró el almacén de certificados del sistema");
  }
}

OpenSSLTransport::~OpenSSLTransport() {
  if (state_ && state_->context) SSL_CTX_free(state_->context);
}

HttpResponse OpenSSLTransport::send(const HttpRequest& request) {
  const Url url = parseUrl(request.url);

  // Un proxy corporativo se respeta sin configuración extra.
  std::string proxy = url.secure ? environment("HTTPS_PROXY") : environment("HTTP_PROXY");
  if (proxy.empty()) {
    proxy = url.secure ? environment("https_proxy") : environment("http_proxy");
  }

  std::string connectHost = url.host;
  std::string connectPort = url.port;
  bool tunneling = false;
  if (!proxy.empty()) {
    const Url proxyUrl = parseUrl(proxy);
    connectHost = proxyUrl.host;
    connectPort = proxyUrl.port;
    tunneling = true;
  }

  Socket socket(connectTo(connectHost, connectPort, request.timeoutSeconds));

  if (tunneling && url.secure) {
    Stream plain(socket.get(), nullptr);
    plain.writeAll("CONNECT " + url.host + ":" + url.port + " HTTP/1.1\r\nHost: " +
                   url.host + ":" + url.port + "\r\n\r\n");
    std::string header;
    while (header.find("\r\n\r\n") == std::string::npos) {
      if (readMore(plain, header)) break;
    }
    if (header.find(" 200") == std::string::npos) {
      throw TransportError("el proxy rechazó el túnel hacia " + url.host);
    }
  }

  SSL* ssl = nullptr;
  if (url.secure) {
    ssl = SSL_new(state_->context);
    if (ssl == nullptr) throw TransportError("no se pudo iniciar la sesión TLS");
    SSL_set_fd(ssl, socket.get());
    SSL_set_tlsext_host_name(ssl, url.host.c_str());
    SSL_set1_host(ssl, url.host.c_str());
    if (SSL_connect(ssl) != 1) {
      const unsigned long code = ERR_get_error();
      char reason[256];
      ERR_error_string_n(code, reason, sizeof(reason));
      SSL_free(ssl);
      throw TransportError(std::string("falló el saludo TLS con ") + url.host + ": " +
                           reason);
    }
  }

  struct SslGuard {
    SSL* ssl;
    ~SslGuard() {
      if (ssl) {
        SSL_shutdown(ssl);
        SSL_free(ssl);
      }
    }
  } guard{ssl};

  Stream stream(socket.get(), ssl);

  std::string head = request.method + " " + (tunneling && !url.secure ? request.url : url.path) +
                     " HTTP/1.1\r\n";
  head += "Host: " + url.host + "\r\n";
  head += "Connection: close\r\n";
  head += "User-Agent: HarmoniQ-cpp/1.1.0\r\n";
  bool hasLength = false;
  for (const auto& [key, value] : request.headers) {
    if (lower(key) == "content-length") hasLength = true;
    head += key + ": " + value + "\r\n";
  }
  if (!request.body.empty() && !hasLength) {
    head += "Content-Length: " + std::to_string(request.body.size()) + "\r\n";
  }
  head += "\r\n";

  stream.writeAll(head);
  if (!request.body.empty()) stream.writeAll(request.body);

  std::string raw;
  while (true) {
    if (readMore(stream, raw)) break;
  }
  if (raw.empty()) throw TransportError("el servidor cerró sin responder");

  const auto split = raw.find("\r\n\r\n");
  if (split == std::string::npos) throw TransportError("la respuesta no trae encabezados");

  HttpResponse response;
  std::istringstream headers(raw.substr(0, split));
  std::string line;
  std::getline(headers, line);
  {
    const auto first = line.find(' ');
    if (first == std::string::npos) throw TransportError("estado HTTP ilegible");
    response.status = std::atoi(line.c_str() + first + 1);
  }
  while (std::getline(headers, line)) {
    const auto colon = line.find(':');
    if (colon == std::string::npos) continue;
    response.headers[lower(trim(line.substr(0, colon)))] = trim(line.substr(colon + 1));
  }

  response.body = raw.substr(split + 4);
  const auto encoding = response.headers.find("transfer-encoding");
  if (encoding != response.headers.end() && lower(encoding->second).find("chunked") !=
                                                std::string::npos) {
    response.body = decodeChunked(response.body);
  }
  return response;
}

std::shared_ptr<Transport> defaultTransport() {
  static std::shared_ptr<Transport> transport = std::make_shared<OpenSSLTransport>();
  return transport;
}

}  // namespace harmoniq
