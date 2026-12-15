#pragma once

#include <map>
#include <memory>
#include <string>

namespace harmoniq {

/** Una petición HTTP tal como la recibe el transporte. */
struct HttpRequest {
  /** El verbo HTTP. */
  std::string method;
  /** La URL completa. */
  std::string url;
  /** Las cabeceras, donde viaja la credencial. */
  std::map<std::string, std::string> headers;
  /** El cuerpo de la petición, si lo lleva. */
  std::string body;
  /** Segundos que se espera antes de rendirse. */
  double timeoutSeconds = 120;
};

/** La respuesta cruda del servidor. */
struct HttpResponse {
  /** El estado HTTP. */
  int status = 0;
  std::map<std::string, std::string> headers;  // claves en minúsculas
  /** El cuerpo de la respuesta. */
  std::string body;
};

/**
 * Cómo habla la librería con la red.
 *
 * Se puede sustituir por libcurl, cpp-httplib o el cliente de la casa:
 * basta implementar esta interfaz y pasarla al cliente.
 */
class Transport {
 public:
  virtual ~Transport() = default;
  /** Lanza TransportError si no se pudo hablar con el servidor. */
  virtual HttpResponse send(const HttpRequest& request) = 0;
};

/**
 * Implementación por omisión sobre OpenSSL. Verifica el certificado contra
 * el almacén del sistema y respeta HTTPS_PROXY si está definido.
 */
class OpenSSLTransport : public Transport {
 public:
  OpenSSLTransport();
  ~OpenSSLTransport() override;

  /** Hace la llamada con OpenSSL y devuelve la respuesta. */
  HttpResponse send(const HttpRequest& request) override;

 private:
  struct State;
  std::unique_ptr<State> state_;
};

/** El transporte que se usa si no se pasa otro. */
std::shared_ptr<Transport> defaultTransport();

}  // namespace harmoniq
