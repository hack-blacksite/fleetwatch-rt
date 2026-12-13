# QNX FleetWatch RT — entrega preparada 2026-12-13
Cierre oficial: 2026-12-15 14:00 EST. Categoría: Automotive & Mobility.
## Verificado hoy
- make test: 10/10 unitarias + 8/8 integración ALL PASSED (evidencia/entrega-2026-12-13-tests.txt)
- Demo real: camion-02 alert=1 en silencio, alert=0 al volver (evidencia/entrega-2026-12-13-demo.txt)
- Compilación real qcc SDP 8.0 aarch64le+x86_64 en PC de José 2026-12-13 (evidencia/qnx-compilacion-2026-12-13.txt)
- Video 50s: evidencia/demo-fleetwatch-rt.mp4
- Grep público limpio (solo "opaque token" en comentario de código)
## Falta SOLO navegador de José (no inventar URLs)
1. Repo público GitHub hack-blacksite/fleetwatch-rt (MIT) subiendo fleetwatch-rt-repo.zip / archivos
2. Subir video a YouTube público (o Loom si Devpost lo acepta) y pegar URL
3. qnx.devpost.com: pegar DESCRIPCION-DEVPOST.md sección A + repo + video + codelab docs/CODELAB.md, enviar y capturar confirmación
## Honesto
QEMU IFS booteable NO hecho: qnx/buildfile es fragmento sin base procnto/startup. No afirmar corrida QEMU.
