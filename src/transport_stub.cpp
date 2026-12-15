// Transporte vacío: se compila cuando HARMONIQ_WITH_OPENSSL está apagado.
// Circuitos, simulador y exportaciones siguen funcionando sin red; para
// hablar con el backend se pasa un Transport propio al cliente.
#include "harmoniq/transport.hpp"

#include "harmoniq/errors.hpp"

namespace harmoniq {

std::shared_ptr<Transport> defaultTransport() {
  throw TransportError(
      "esta compilación no trae transporte HTTP; pasa uno propio en "
      "HarmoniQClient::Options::transport o recompila con HARMONIQ_WITH_OPENSSL");
}

}  // namespace harmoniq
