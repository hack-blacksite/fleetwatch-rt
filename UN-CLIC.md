# QNX Global Hackathon — kit entrega 1-clic (actualizado 2026-12-11 noche)

**Cierre oficial 15 dic 2026 14:00 EST · entrega interna 13 dic.
Nada publicado ni enviado.**
Re-verificado esta noche en host: `make test` → **10/10 unitarias +
8/8 integración OK**; `tests/run_demo.sh` exit 0 (camion-02 alert=1 en
silencio, alert=0 al volver, ALERT en log del daemon).
Comando único para grabar la demo host:
```
cd ~/workspace/qnx-hackathon && make test && sh tests/run_demo.sh
```
OJO honesto: esto es backend POSIX en host. La compilación real con
qcc/QNX y la corrida en QEMU aún NO están hechas — no afirmarlas.

## Bloqueos navegador/PC exactos (en orden)
1. **Descarga SDP sin confirmar:** según agenda verificada, cuenta myQNX
   creada y licencia SDP 8.0 perpetua no comercial OTORGADA el 2026-12-10;
   el clic de descarga del instalador QNX Software Center para Linux no
   mostró indicador. **Acción:** revisar panel de descargas del Chrome de
   José; si no bajó, re-descargar desde su cuenta myQNX.
2. Instalar SDP, compilar `make qnx QNX_ARCH=x86_64` y correr en QEMU;
   guardar transcripción en evidencia/. Sin esto, el video solo puede
   mostrar host — decidir con José si se espera al QEMU (interna 13 dic).
3. **Repo público** (solo con sí de José): este contenido + LICENSE MIT
   visible en el About. Hoy NO existe, no hay URL que pegar.
4. **Video <3 min** siguiendo tests/run_demo.sh, público en YouTube.
   Hoy NO existe.
5. **Formulario qnx.devpost.com:** pegar DESCRIPCION-DEVPOST.md sección A
   (ya actualizada a 10/10 + 8/8), categoría Automotive & Mobility,
   URL repo, URL video, URL codelab (docs/CODELAB.md, campo bonus —
   necesita URL pública, sale del repo del paso 3).
6. Enviar antes del 13 dic con sí de José; capturar confirmación.

## Textos listos
DESCRIPCION-DEVPOST.md sección A completa. Los únicos huecos son
repo/video, marcados allí como pendientes reales — se pegan las URLs
resultantes de los pasos 3–4, ninguna inventada.
