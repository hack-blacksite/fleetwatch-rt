# Descripción para Devpost — FleetWatch RT (QNX Global Hackathon)

> Nota de idioma: las reglas oficiales exigen que TODO el material del
> envío esté en inglés (o con traducción al inglés). Por eso el texto
> listo para pegar en el formulario va en inglés (sección A) y debajo
> va la versión en español (sección B) como referencia.

---

## A. Texto para el formulario (inglés, listo para pegar)

**Project name:** FleetWatch RT

**Tagline:** A real-time watchdog that turns a silent truck into an
alarm — native QNX 8.0 message passing, pulse-driven deadlines, and a
`/dev/fleetwatch` resource manager.

**Category:** Automotive & Mobility

**Description:**

FleetWatch RT is a real-time fleet telemetry watchdog built for QNX
8.0, by the engineering team of GlobalTrackExpress, a logistics company
in Panama whose trucks report GPS positions on fixed schedules.

The problem: when a truck stops reporting, the cause can be a
breakdown, a theft, a dead zone or a driver in trouble — and today a
human notices the silence minutes or hours too late.

How it works: every vehicle unit registers with the daemon promising a
reporting period and a hard deadline. fleetwatchd tracks every promise.
If the deadline expires with no sample, an alert fires at that moment,
the missed windows are counted, and when the vehicle reports again the
alert clears automatically. Arrival jitter against the promised period
is tracked per vehicle, so a degrading link is visible before it goes
silent.

Why QNX: vehicles rendezvous with the daemon through native Neutrino
message passing (name_attach / name_open, MsgSend / MsgReceive) —
synchronous and priority-inheriting. The watchdog tick is a kernel
pulse from a POSIX timer armed with SIGEV_PULSE, so the daemon never
polls. Live fleet status is published as a file, /dev/fleetwatch, via a
QNX resource manager: `cat /dev/fleetwatch` is the whole operator
interface. A crashing client cannot take the watchdog down — that is
the microkernel doing its job.

One transport API, two backends: the same application code runs on QNX
native IPC for the target and on POSIX message queues for host
development, where the full battery runs green: 10/10 unit tests of the
watchdog rules engine and 8/8 end-to-end integration checks (daemon +
two vehicles, one killed mid-run, alert verified). The rules engine is
pure logic with explicit timestamps, so deadline behaviour is tested
deterministically.

**How QNX is used (evidence):** QNX-specific source in
`src/fw_ipc_qnx.c` (native message passing, SIGEV_PULSE) and
`src/fw_resmgr_qnx.c` (resource manager); qcc build in the top-level
`Makefile` (`qnx` target, aarch64le and x86_64) and `qnx/Makefile`;
mkifs system-image fragment in `qnx/buildfile` (QEMU x86_64). QNX
version: SDP 8.0. Toolchain: qcc.

**Built with:** QNX Neutrino 8.0 (SDP), C11, qcc, native message
passing, SIGEV_PULSE, resource managers, POSIX timers/message queues
(host backend), Python (integration tests).

**Try it / repo:** PENDIENTE REAL — pegar la URL resultante al crear el repo público (ver UN-CLIC.md paso 3)

**Video:** PENDIENTE REAL — pegar la URL resultante al publicar el video (ver UN-CLIC.md paso 4)

---

## B. Versión en español (referencia)

**Nombre:** FleetWatch RT

**Eslogan:** Un vigilante en tiempo real que convierte un camión en
silencio en una alarma: paso de mensajes nativo de QNX 8.0, plazos por
pulsos del kernel y un resource manager en `/dev/fleetwatch`.

**Categoría:** Automotive & Mobility

**Descripción:** FleetWatch RT es un vigilante de telemetría de flotas
en tiempo real para QNX 8.0, construido por el equipo de ingeniería de
GlobalTrackExpress (logística, Panamá). Cada unidad vehicular se
registra prometiendo un periodo de reporte y una fecha límite dura; si
el plazo vence sin muestra, la alerta salta en ese momento, las faltas
se contabilizan y al volver el vehículo la alerta se limpia sola. El
IPC es el paso de mensajes nativo de Neutrino (síncrono, con herencia
de prioridad); el tick del watchdog es un pulso del kernel
(`SIGEV_PULSE`), sin sondeos; el estado de la flota se publica como el
archivo `/dev/fleetwatch` mediante un resource manager. El mismo
código corre con backend POSIX en el host, donde la batería completa
pasa: 10/10 pruebas unitarias y 8/8 de integración.

---

## C. Checklist de envío (cierre oficial: 15 dic 2026, 14:00 EST · interno: 13 dic)

Hecho:
- [x] Proyecto construido y probado en host (10/10 unitarias, 8/8 integración) — evidencia en `evidencia/`
- [x] Fuentes QNX verificadas por sintaxis contra la API pública de QNX 8.0 — `evidencia/verificacion-qnx-src.txt`
- [x] README con instrucciones de compilación/ejecución (versión QNX, objetivo, toolchain) + README.es.md
- [x] LICENSE (MIT) en la raíz
- [x] Codelab para el premio bonus Best Codelab/Tutorial — `docs/CODELAB.md`
- [x] Texto del formulario listo (este documento, sección A)

Pendiente (pasos de José / navegador):
- [x] Cuenta myQNX creada y licencia SDP 8.0 perpetua no comercial OTORGADA (2026-12-10, agenda verificada)
- [ ] **Descarga del instalador QNX Software Center SIN CONFIRMAR** — revisar panel de descargas del Chrome de José / re-descargar; sin esto no hay compilación real con qcc ni corrida en QEMU
- [ ] Compilar `make qnx QNX_ARCH=x86_64` con el SDP y correr la demo en QEMU (verificar contra `evidencia/demo-2026-12-09.txt`)
- [ ] Crear el repo público (GitHub/GitLab/Bitbucket) con este contenido y la licencia visible en el About
- [ ] Grabar el video demo (< 3 min, siguiendo `tests/run_demo.sh`), subirlo a YouTube como público y pegar la URL
- [ ] Completar el formulario en qnx.devpost.com: categoría Automotive & Mobility, URL del repo, descripción (sección A), URL del video, URL del codelab (campo del premio bonus)
- [ ] Enviar antes del 13 dic (fecha interna); cierre oficial 15 dic 2026, 14:00 EST
