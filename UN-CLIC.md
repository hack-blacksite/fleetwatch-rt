# QNX Global Hackathon — kit entrega 1-clic (actualizado 2026-12-14)

**Cierre oficial 15 dic 2026 14:00 EST · categoría Automotive & Mobility.**
**Nada enviado a Devpost todavía; ningún video público subido.**

Repo público YA creado y desplegado:
https://github.com/hack-blacksite/fleetwatch-rt

## Verificado

- `make check` en revisión del 14 dic 2026: exit 0,
  **10/10 unitarias + 8/8 integración ALL PASSED**, con
  `-Werror -Wpedantic` y ASan/UBSan.
- CI de GitHub Actions (`make check`) y `.gitignore` añadidos el
  2026-12-13.
- Compilación real con `qcc` SDP 8.0 para aarch64le y x86_64 en la PC
  el 2026-12-13; evidencia en
  `evidencia/qnx-compilacion-2026-12-13.txt`.
- Demo guiada `tests/run_demo.sh`: camion-02 entra en silencio,
  `alert=1`; al volver a reportar, `alert=0` y la alerta se limpia.
- Kit de entrega en el repo: `DESCRIPCION-DEVPOST.md` y
  `ENTREGA-QNX-2026-12-13.md`, con guion de video de 2:00–2:30
  (límite de la casa: <3 min).

Comando único para repetir la verificación en host:

```
make check && sh tests/run_demo.sh
```

## Honesto — lo que NO está hecho

- **IFS booteable en QEMU aún NO corrido.** No afirmar corrida QEMU
  hasta verla; `qnx/make-ifs.sh` lo construye en la PC con SDP y sin
  SDP se detiene fail-closed.
- **Video público aún NO existe.** En el repo hay
  `evidencia/demo-fleetwatch-rt.mp4` (50 s), pero no hay URL pública
  de Loom/YouTube y ese corte no cumple el guion de 2:00–2:30.
- **Envío a Devpost aún NO hecho** y sin confirmación capturada.
- Test final con José: pendiente.

## Pasos que faltan (en orden, con aprobación de José)

1. Decidir si se corre el IFS en QEMU en la PC con SDP antes de
   enviar, o se entrega honesto sin corrida QEMU.
2. Grabar y subir el video público de 2:00–2:30 siguiendo
   `tests/run_demo.sh` y el guion de `ENTREGA-QNX-2026-12-13.md`
   (Loom o YouTube público); pegar la URL resultante, ninguna
   inventada.
3. Formulario en qnx.devpost.com: pegar `DESCRIPCION-DEVPOST.md`
   sección A, categoría Automotive & Mobility, URL del repo
   (arriba), URL del video (paso 2) y URL del codelab
   (`docs/CODELAB.md` en el repo, campo bonus).
4. Enviar solo con el sí de José y capturar la confirmación.
5. Redes sociales al final, con aprobación de José.

## Textos listos

`DESCRIPCION-DEVPOST.md` sección A completa y guion de video en
`ENTREGA-QNX-2026-12-13.md`. Los únicos huecos reales son la URL del
video público y, si se decide correrlo, la evidencia QEMU.
