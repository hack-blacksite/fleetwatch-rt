# FleetWatch RT — vigilante de telemetría de flotas en tiempo real para QNX 8.0

**QNX Global Hackathon 2026 · Categoría: Automotive & Mobility**
**Equipo: HACK-BLACKSITE (GlobalTrackExpress, Panamá)**

> English version: [README.md](README.md)

## El problema

GlobalTrackExpress opera flotas de reparto en todo Panamá. Cada camión
reporta su posición con una periodicidad fija — hasta que uno deja de
hacerlo. Un reporte perdido puede significar una avería en la carretera
Interamericana, un vehículo robado, una zona sin cobertura o un
conductor en problemas. Hoy, un humano nota el silencio minutos u horas
después.

FleetWatch RT convierte el silencio mismo en una alarma — en tiempo
acotado y determinista, sobre un sistema operativo de tiempo real.

## Qué hace

Cada unidad vehicular promete dos números al registrarse: un **periodo
de reporte** (p. ej. cada 500 ms) y una **fecha límite dura** (p. ej.
1500 ms). `fleetwatchd` vigila cada promesa:

- Llega una muestra a tiempo → se actualizan las estadísticas de jitter.
- La fecha límite pasa sin muestra → la **alerta salta en el momento en
  que vence el plazo**, la falta se contabiliza y el operador la ve.
- El vehículo vuelve a reportar → la alerta se limpia sola.

Sin bucles de sondeo, sin cron, sin un humano mirando un mapa. El daemon
se bloquea esperando mensajes y solo despierta por un mensaje o por su
pulso de vigilancia.

## Por qué QNX

Es exactamente la carga para la que QNX Neutrino fue diseñado:

- **Paso de mensajes nativo.** Los vehículos se citan con el daemon vía
  `name_attach` / `name_open` y `MsgSend` / `MsgReceive`. El IPC es
  síncrono y con **herencia de prioridad**: un mensaje vehicular de alta
  prioridad desplaza trabajo de menor prioridad mientras se atiende.
- **Watchdog por pulsos.** El verificador de plazos no es un bucle con
  sleep: un timer POSIX armado con `SIGEV_PULSE` entrega un pulso del
  kernel al propio canal del daemon cada 100 ms. Cero espera activa,
  latencia acotada.
- **Resource manager.** El daemon publica su estado en vivo como un
  archivo, **`/dev/fleetwatch`** — cualquier operador o script puede
  hacer `cat`. Es el patrón clásico de resource manager de QNX
  (`resmgr_attach`, `iofunc_*`, bucle de dispatch).
- **Aislamiento del microkernel.** Si un cliente vehicular cae, el
  vigilante no cae con él; el daemon solo ve mensajes.

## Arquitectura

Una sola API de transporte (`include/fw_ipc.h`), dos backends:

| Backend | Archivo | Uso |
|---|---|---|
| Paso de mensajes nativo de QNX | `src/fw_ipc_qnx.c` | El objetivo real (QNX 8.0) |
| Colas de mensajes POSIX | `src/fw_ipc_posix.c` | Desarrollo en host + pruebas automáticas |

El código de aplicación (`fleetwatchd.c`, `vehicle.c`, `fwstat.c`) y el
motor de reglas (`fw_rules.c`) son idénticos en ambos. El motor de
reglas es lógica pura con marcas de tiempo explícitas: el
comportamiento del watchdog se prueba por unidad de forma
determinista, sin sleeps y sin pruebas frágiles.

## Compilar y ejecutar

### Host (Linux — desarrollo y pruebas)

```sh
make            # compila build/host/{fleetwatchd,vehicle,fwstat}
make test       # 9 pruebas unitarias + integración de extremo a extremo
```

### QNX 8.0 (el objetivo)

Requisito: **QNX SDP 8.0** de
[QNX Everywhere](https://qnx.software/en/developers/get-started/qnx-everywhere)
(gratuito para uso no comercial), con `qcc` en el PATH.

```sh
make qnx                       # objetivo aarch64le
make qnx QNX_ARCH=x86_64       # objetivo x86_64 (QEMU)
# o dentro de un workspace QNX:  cd qnx && make
```

Imagen QEMU arrancable: fragmento `qnx/buildfile` (mkifs), que instala
los tres binarios y arranca `fleetwatchd` al boot.

### La demo

```sh
./build/host/fleetwatchd
./build/host/vehicle --id 1 --name camion-01 --period-ms 500 --deadline-ms 1500
./build/host/vehicle --id 2 --name camion-02 --period-ms 500 --deadline-ms 1500 \
    --silent-after-sec 4 --silent-for-sec 5
./build/host/fwstat        # en QNX, equivalente: cat /dev/fleetwatch
```

Historia esperada: `camion-02` incumple su plazo → el daemon imprime
`ALERT vehicle 2 (camion-02) missed its deadline (1500 ms)` → el camión
vuelve → `vehicle 2 (camion-02) back online, alert cleared`.

Versión guionizada (la que sigue el video): `tests/run_demo.sh`.

## Evidencia de uso de QNX

- `src/fw_ipc_qnx.c` — IPC nativo: `name_attach`, `name_open`,
  `MsgSend`/`MsgReceive`/`MsgReply`, pulsos con `SIGEV_PULSE`.
- `src/fw_resmgr_qnx.c` — resource manager en `/dev/fleetwatch`.
- `Makefile` (objetivo `qnx`) y `qnx/Makefile` — compilación con `qcc`.
- `qnx/buildfile` — fragmento de imagen de sistema (mkifs) para QEMU.
- Instrucciones con versión de QNX (SDP 8.0), objetivos (aarch64le,
  x86_64 QEMU) y toolchain (qcc).

La batería automática (10/10 unitarias, 8/8 de integración) corre hoy
sobre el build de host; las transcripciones están en `evidencia/`.

## Licencia

MIT — ver [LICENSE](LICENSE).

---

Construido por **HACK-BLACKSITE**, el equipo de ingeniería de
[GlobalTrackExpress](https://globaltrackexpress.com) (Panamá).
