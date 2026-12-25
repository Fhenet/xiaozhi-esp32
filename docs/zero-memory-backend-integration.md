# ZERO — integración con el backend Xiaozhi

## Estado del firmware

La rama `zero-memory-hybrid` compiló correctamente en GitHub Actions en el checkpoint anterior:
- Run: `51848244286`
- Job: `build-zero-normal` — success
- La compilación no demuestra funcionamiento físico ni integración de memoria con el LLM.

La rama estable `zero-assets-nine-emotions-volume100` no debe modificarse. No cambiar micrófono, wakeword, pantalla, GIFs ni LED.

## Hallazgos del backend oficial autoalojable

Se inspeccionó el repositorio público `xinnan-tech/xiaozhi-esp32-server`:
- El backend implementa clientes MCP de servidor en `core/providers/tools/server_mcp/`.
- El archivo de configuración es `data/.mcp_server_settings.json`.
- El cliente admite `stdio`, SSE y `streamable-http`; para ZERO elegimos `stdio`, porque el backend inicia el proceso local y no hace falta abrir un puerto de red.
- La configuración `stdio` admite `command`, `args` y variables `env`.
- El administrador carga las herramientas MCP y las publica al gestor de herramientas de la conversación.
- El backend también contiene proveedores de memoria seleccionables, pero todavía no se ha validado cuál conviene para ZERO.

## Implementación en esta rama

### Puente MCP local

`memory-service/mcp_server.py` implementa un servidor MCP basado en `MCPServer` del SDK 2.3.0, que usa SQLite y transporte stdio:
- `memory_save`: guarda o actualiza recuerdos con UUID.
- `memory_search`: búsqueda local por palabras clave.
- `memory_list`: lista recuerdos.
- `memory_delete`: borra por UUID exacto.

Categorías admitidas: `profile`, `episodic`, `project`. La base de datos queda en el perfil local del usuario de Windows, salvo que se indique `ZERO_MEMORY_DB`.

La configuración de Xiaozhi debe agregarse —sin borrar otros servidores MCP— en `data/.mcp_server_settings.json`. Ejemplo, reemplazando rutas por las reales:

```json
{
  "mcpServers": {
    "ZERO-private-memory": {
      "command": "C:\\path\\to\\python.exe",
      "args": [
        "C:\\path\\to\\xiaozhi-esp32\\memory-service\\mcp_server.py"
      ],
      "env": {
        "ZERO_MEMORY_DB": "C:\\Users\\YOUR_USER\\.zero\\memory.sqlite3"
      }
    }
  }
}
```

El SDK MCP se fija en `memory-service/requirements-dev.txt` a `mcp==2.3.0`, la misma versión declarada por el backend consultado.

### API REST y firmware

`memory-service/app.py` sigue siendo una API REST separada para una futura sincronización del dispositivo. No es el puente MCP. El firmware ofrece herramientas de memoria NVS local, pero todavía no hay protocolo de sincronización entre NVS y SQLite.

## Pruebas

Se añadieron pruebas unitarias para el flujo SQLite del servidor MCP y se amplió el workflow `ZERO memory service tests` para ejecutar pruebas REST y MCP. Los tests unitarios y el protocolo stdio están aprobados en GitHub Actions (Run #9, commit `1380b573792b91f9ae4997cff7af8501848f17ab`). El test inicia el proceso como hijo, realiza handshake, descubre las cuatro herramientas y prueba guardar/buscar/borrar.

## Lo que todavía no está terminado

- No se ha validado el arranque del servidor MCP desde una instalación real de Xiaozhi en Windows. El protocolo stdio está probado con el SDK, no con una instalación local completa.
- No se ha probado que el LLM llame a las herramientas con consistencia ni que recupere recuerdos antes de responder.
- No existe extracción automática fiable de hechos duraderos ni política de privacidad integrada en el prompt del agente. La nueva guía `docs/zero-memory-xiaozhi-setup.md` documenta cómo configurarlo y una política inicial para el system prompt.
- La búsqueda es keyword-based; no hay embeddings ni búsqueda semántica.
- No existe cola offline, sincronización autenticada ESP32↔PC, resolución de conflictos ni pruebas de reconexión.
- Cambiar ZERO del servicio público al backend autoalojado exige configurar el servidor de dispositivo y tener una ruta de red hacia la PC. No se ha cambiado ese endpoint.
- El usuario debe instalar y configurar el backend Xiaozhi autoalojado en su PC; esta rama no lo instala automáticamente.

No flashear como memoria híbrida terminada hasta superar pruebas de CI, integración real del backend, compilación final y pruebas controladas de hardware.


## Memoria nativa de Xiaozhi

El backend oficial también ofrece `mem_local_short`, que resume el diálogo al cerrar la conexión y guarda localmente en `data/.memory.yaml` cuando no se usa configuración remota. `nomem` desactiva esa memoria integrada. Para evitar dos almacenes paralelos durante la primera prueba, la guía recomienda `nomem` y usar SQLite MCP como memoria duradera. Si se conserva `mem_local_short`, hay que aceptar que crea un resumen separado.
