# QNX FleetWatch RT — entrega 2026-12-13 (actualizado tarde)
Cierre oficial: 2026-12-15 14:00 EST. Categoría: Automotive & Mobility.
Repo público YA creado con código desplegado: https://github.com/hack-blacksite/fleetwatch-rt
## Verificado
- make check: -Werror -Wpedantic + ASan/UBSan, 10/10 unitarias + 8/8 integración ALL PASSED
- clang --analyze: limpio. Demo guiada completa exit 0 (alert=1 en silencio, alert=0 al volver)
- Compilación real qcc SDP 8.0 aarch64le+x86_64 en PC de José 2026-12-13 (evidencia/qnx-compilacion-2026-12-13.txt)
- CI GitHub Actions (make check) + .gitignore añadidos 2026-12-13
## Orden de José (regla de proyectos)
1. Git primero (HECHO, URL arriba) 2. Test/verificación con José
3. Ejecución en su casa (Devpost) 4. Video Loom tiempo de proyecto (guion 2:00-2:30, límite casa <3 min; NO video de 46 s)
5. Redes sociales AL FINAL, con aprobación de José (encargado de marcas)
## Guion Loom 2:00-2:30 (solo ventana del proyecto)
0:00-0:20 problema: camión que deja de reportar. 0:20-0:50 arquitectura QNX (MsgSend, pulso, /dev/fleetwatch).
0:50-1:40 demo en vivo tests/run_demo.sh: silencio -> ALERT -> regreso -> alert cleared.
1:40-2:10 make check verde 10/10+8/8 y compilación qcc aarch64le/x86_64. 2:10-2:30 cierre + repo.
## Honesto
- IFS booteable QEMU aún NO corrido: qnx/make-ifs.sh lo construye en la PC con SDP
  (source ~/qnx800/qnxsdp-env.sh && sh qnx/make-ifs.sh); sin SDP se detiene fail-closed.
  No afirmar corrida QEMU hasta verla.
- Falta: test con José, video Loom, envío Devpost con confirmación capturada.
