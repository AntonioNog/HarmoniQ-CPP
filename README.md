# HarmoniQ · C++

[![Pruebas](https://github.com/AntonioNog/HarmoniQ-CPP/actions/workflows/test.yml/badge.svg)](https://github.com/AntonioNog/HarmoniQ-CPP/actions/workflows/test.yml)

[Python](https://github.com/AntonioNog/HarmoniQ-Python) · [C++](https://github.com/AntonioNog/HarmoniQ-CPP) · [JavaScript](https://github.com/AntonioNog/HarmoniQ-JavaScript) · [Swift](https://github.com/AntonioNog/HarmoniQ-Swift)

Biblioteca C++20 para circuitos cuánticos, simulación local, ruido y transporte HTTPS opcional. La interfaz pública se incluye desde `<harmoniq/harmoniq.hpp>`.

```cpp
#include <harmoniq/harmoniq.hpp>
#include <iostream>
int main() {
    auto sim = harmoniq::local(42);
    auto run = sim.run(harmoniq::QuantumCircuit::bell(), 1024);
    std::cout << run.toString();
}
```

Usa CMake 3.16 o posterior y un compilador C++20. Para reproducir las pruebas locales sin OpenSSL, añade `-DHARMONIQ_WITH_OPENSSL=OFF` al primer comando.

## Compilar

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build
```

En un proyecto propio:

```cmake
add_subdirectory(harmoniq)
target_link_libraries(mi_app PRIVATE harmoniq::harmoniq)
```

Sin OpenSSL disponible: `-DHARMONIQ_WITH_OPENSSL=OFF`. Circuitos, simulador y
exportaciones siguen funcionando; para hablar con el backend se pasa un
`Transport` propio.

## Tres formas de empezar

```cpp
auto q = harmoniq::connect("qk_live_…");                  // API key, se valida sin costo
auto q = harmoniq::signIn("correo@dominio", "contraseña"); // sesión
auto sim = harmoniq::local(42);                            // simulador, sin red ni costo
```

`connect` valida la clave contra `/api-keys/calculate-credits`, que cotiza pero
no cobra.

## Circuitos

```cpp
harmoniq::QuantumCircuit c(3);
c.h(0)
 .cx(0, 1)
 .ry(2, harmoniq::kPi / 3)
 .ccx(0, 1, 2)
 .measureAll();

std::cout << c.diagram() << "\n";
std::cout << harmoniq::toOpenQASM(c);
```

```
q0 ├──H────●────●──┤
q1 ├───────X────●──┤
q2 ├─RY─────────X──┤
meas: 0,1,2
```

Compuertas: `i x y z h s t sdg tdg sx sxdg`, rotaciones `rx ry rz phase u`,
de varios cúbits `cx cz cphase ccx swap rxx rzz`, y `barrier reset measure
measureAll hAll controlled`.

Circuitos listos: `QuantumCircuit::bell()`, `::ghz(n)`, `::qft(n)`,
`::uniform(n)`, `::rotation(θ)`.

Convención de bits: **el cúbit 0 es el carácter de más a la izquierda**. En 3
cúbits, `x(0)` da `100`.

## Resultados

```cpp
const auto run = sim.run(harmoniq::QuantumCircuit::ghz(3), 4096);
const auto& counts = run.counts;

counts.probability("000");   // 0.502
counts.mostLikely();         // "000"
counts.marginal({0, 1});     // traza fuera el cúbit 2
counts.expectationZ(0);      // ⟨Z₀⟩
counts.parity();             // ⟨Z⊗Z⊗Z⟩
counts.entropy();            // entropía de Shannon en bits
std::cout << counts.histogram();
```

## Simulador local

Dos motores. Sin ruido usa vector de estado (hasta 22 cúbits); con ruido pasa a
matriz de densidad (hasta 10).

```cpp
sim.statevector(c).bloch(0);          // vector de Bloch
sim.densityMatrix(c, noise).purity(); // tr(ρ²)

harmoniq::RunOptions options;
options.shots = 1024;
options.noise = noise;
sim.run(c, options);
```

### Ruido

```cpp
const harmoniq::NoiseModel noise(
    /*depolarizingSingle=*/0.001,
    /*depolarizingTwo=*/0.01,
    /*dephasing=*/0.002,
    /*amplitudeDamping=*/0.0005,
    /*readoutError=*/0.015);
```

Cada canal cumple su fórmula analítica, verificado en las pruebas:
despolarizante con p = 3/4 da el estado máximamente mezclado; desfase deja
⟨X⟩ = 1 − 2p; amortiguamiento deja P(1) = 1 − γ. Los canales se aplican en
forma cerrada sobre los cuatro bloques de cada cúbit, sin operadores de Kraus
ni copias del estado.

Los parámetros físicos de la plataforma se traducen con
`NoiseModel::trappedIon(temperatura, estabilidad, ruidoLáser, calibración)`:

```cpp
harmoniq::RunOptions options;
options.temperature = 0.5;
options.magneticFieldStability = 0.98;
```

Esa traducción es una convención de HarmoniQ, calibrable pero **no idéntica
número por número al backend**. Para resultados comparables con el hardware,
ejecuta en remoto.

## Viaje redondo con el compositor

```cpp
const auto stored = q.circuitsSave(c, "Mi circuito");
auto back = q.circuitsLoad(stored["id"].asLoose());  // vuelve como QuantumCircuit
q.run(back.x(0), 512);                                // y se puede seguir editando
```

Se conservan compuertas, parámetros, mediciones y la rejilla (columna y fila),
así que el circuito se ve igual en el compositor web.

## Diagnóstico

```cpp
std::cout << harmoniq::diagnose(q).report();
```

```
┌─ Diagnóstico de HarmoniQ 1.0.0
│  backend      PlanQ (https://api-planq.dev.com.pro)
│  credencial   apiKey(qk_live_abc…)
├─
│  ✓ Credencial           API key aceptada  (284 ms)
│  ✓ Estimación de costo  ≈ 3 créditos por 128 disparos  (190 ms)
│  ✓ Orden de bits        coincide con el simulador local (cúbit 0 a la izquierda: 10)
├─
│  Todo en orden: la librería habla bien con el backend
└─
```

La revisión de orden de bits es la que más importa: un desacuerdo ahí invierte
en silencio todos los resultados asimétricos.

## Transporte sustituible

El cliente habla con la red por una interfaz. La implementación por omisión usa
OpenSSL, verifica el certificado contra el almacén del sistema y respeta
`HTTPS_PROXY`. Para usar libcurl, cpp-httplib o el cliente de la casa:

```cpp
class MiTransporte : public harmoniq::Transport {
 public:
  harmoniq::HttpResponse send(const harmoniq::HttpRequest& request) override { … }
};

harmoniq::HarmoniQClient::Options options;
options.credential = harmoniq::Credential::apiKey("qk_live_…");
options.transport = std::make_shared<MiTransporte>();
harmoniq::HarmoniQClient q(options);
```

Eso mismo permite probar sin red: las pruebas inyectan un transporte falso.

## Registro

```cpp
auto q = harmoniq::connect("qk_live_…", harmoniq::planq(), harmoniq::LogLevel::Debug);
```

Niveles: `Silent Error Warning Info Debug Trace`. Las credenciales nunca se
imprimen, y hay una prueba que lo verifica.

```
HarmoniQ 19:42:11.284 ✓ ejecución   circuito ejecutado
    estado      completed
    duración    412 ms
    resultados  00 51% · 11 49%
    trabajo     4821
```

## Errores

Cada error trae una sugerencia accionable en `error.hint()`: `InvalidAPIKey`,
`InsufficientCredits`, `Forbidden`, `NotFound`, `InvalidRequest`, `RateLimited`,
`ServerError`, `TransportError`, `MissingCredential`, más los de circuito
(`TooManyQubits`, `RepeatedQubit`, `WrongAngleCount`, `UnsupportedInQASM`…).
Los 5xx y los 429 se reintentan solos con retroceso exponencial.

## Pruebas

```bash
ctest --test-dir build
```

108 pruebas: física del simulador contra valores analíticos, contrato de
serialización con el servidor, viaje redondo del compositor, mapeo de errores,
redacción de credenciales y el cliente contra un transporte falso. Pasan
también bajo `-fsanitize=address,undefined`.

## Rendimiento

Medido en esta máquina (dos núcleos, `-O3 -march=native`), no estimado:

| Trabajo | C++ | JavaScript | Python |
|---|---|---|---|
| Vector de estado, 18 cúbits | 26 ms | 130 ms | 90 ms |
| Vector de estado, 20 cúbits | 117 ms | 518 ms | 558 ms |
| Vector de estado, 22 cúbits | 589 ms | 2 499 ms | — |
| Matriz de densidad, 10 cúbits | 161 ms | 1 994 ms | 1 825 ms |
| Muestreo, 100 000 disparos | 18 ms | 69 ms | — |

El generador pseudoaleatorio es el mismo `mulberry32` en los cuatro lenguajes,
bit a bit: con la misma semilla, C++ y JavaScript devuelven **los mismos
conteos**, no solo la misma distribución. Los diagramas y el OpenQASM salen
idénticos byte por byte.

## Límites, sin adornos

- El simulador es un vector de estado denso: 22 cúbits sin ruido, 10 con ruido.
  No hay ventaja cuántica aquí, es álgebra lineal.
- Su aleatoriedad es pseudoaleatoria, reproducible con semilla, no apta para
  criptografía.
- El modelo de ruido de iones atrapados es una convención de HarmoniQ.
- La API no expone consulta de estado de trabajos, así que `jobsSubmit` entrega
  el id pero la librería no inventa un sondeo.
- El transporte por omisión es síncrono y abre una conexión por solicitud: para
  miles de llamadas concurrentes, inyecta un transporte con pool.
- La convención de orden de bits está verificada contra el simulador local;
  `diagnose()` la verifica contra el servidor.

---

© 2026 José Antonio Noguerón Méndez. HarmoniQ es independiente del proveedor;
PlanQ viene configurado como backend por omisión.


## Desarrollo y soporte

Los ejemplos remotos requieren acceso al proveedor. Guarda las credenciales fuera del repositorio. Al informar un problema, incluye la versión de tu entorno, un circuito mínimo y el resultado esperado. Omite claves, tokens y datos de cuenta.
