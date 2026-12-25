# ZERO — integración con el backend Xiaozhi

## Verificación del firmware

La rama `zero-memory-hybrid` compiló correctamente en GitHub Actions:
- Run: `51848244286`
- Job: `build-zero-normal` — success
- Artefacto: `zero-recovery-jarvis-81643652a542bbdf9a9d9525f8ad16baff83f603`
- La compilación no demuestra todavía funcionamiento físico ni integración de memoria con el LLM.

## Hallazgos del backend oficial autoalojable

Se inspeccionó el repositorio público `xinnan-tech/xiaozhi-esp32-server` (rama `main`):
- `core/providers/tools/device_mcp/mcp_handler.py` recibe `tools/list` del ESP32 y registra las herramientas del dispositivo en el administrador de herramientas de la conversación.
- `core/providers/tools/mcp_endpoint/` implementa conexión a servidores MCP externos.
- La configuración `mcp_endpoint` permite asociar un servidor MCP externo al agente; la documentación oficial describe el despliegue y la configuración desde el panel de control o `.config.yaml`.
- El backend incluye proveedores de memoria seleccionables: `mem_local_short`, `mem0ai`, `powermem` y `nomem`. PowerMem ofrece búsqueda por similitud y puede configurarse con almacenamiento SQLite; `mem_local_short` escribe resúmenes de conversación en `data/.memory.yaml`.

Fuentes del repositorio consultado:
- `docs/mcp-endpoint-enable.md`
- `docs/mcp-endpoint-integration.md`
- `core/providers/tools/device_mcp/mcp_handler.py`
- `core/providers/tools/mcp_endpoint/`
- `core/providers/memory/powermem/powermem.py`
- `core/providers/memory/mem_local_short/mem_local_short.py`
- `config.yaml`

## Implicación para ZERO

Las herramientas `self.memory.*` registradas en el ESP32 pueden ser descubiertas y llamadas por un backend/gateway compatible con MCP. El firmware no hace que el modelo use recuerdos automáticamente: el backend debe exponer esas herramientas al modelo y el prompt/política del agente debe invocarlas cuando corresponda.

Para memoria ampliada en la PC, el camino de integración más directo que se puede verificar en el backend autoalojable es:
1. Ejecutar un servicio MCP privado en la PC, con almacenamiento persistente SQLite y autenticación.
2. Configurarlo como MCP endpoint del agente en el backend Xiaozhi autoalojado.
3. Añadir instrucciones al agente para recuperar recuerdos relevantes antes de responder y guardar solo hechos útiles/duraderos, evitando audio y transcripciones completas.
4. Mantener en el ESP32 un conjunto local pequeño para desconexiones; diseñar una cola con UUID y confirmación de escritura antes de sincronizar con la PC.

## Límites que siguen abiertos

- No se ha verificado que la consola pública `xiaozhi.me` permita configurar un MCP endpoint arbitrario ni que exponga el mismo flujo que el backend autoalojable.
- El usuario todavía no ha elegido ni configurado un backend autoalojado. No asumir que ZERO ya está conectado a él.
- El servicio FastAPI existente en `memory-service/` es una API REST, no un servidor MCP; todavía necesita un adaptador MCP y pruebas de autenticación/transporte.
- El cliente ESP32, la cola offline, el protocolo de sincronización y la recuperación contextual automática no están implementados.
- No flashear esta rama como memoria híbrida terminada. El firmware compiló, pero aún falta validar la ejecución en el dispositivo y el recorrido completo con el backend.
