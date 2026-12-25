# ZERO — conexión real con Xiaozhi (PC)

Esta guía prepara la integración sin cambiar el firmware ni el endpoint que usa ZERO hoy.

## Estado comprobado

- El servidor SQLite de ZERO pasa las pruebas de API.
- El servidor MCP pasa el test de protocolo stdio con `mcp==2.3.0`: handshake, `tools/list`, guardar, buscar y borrar.
- El backend autoalojable Xiaozhi inspeccionado carga `data/.mcp_server_settings.json`, admite procesos `stdio` mediante `command`, `args` y `env`, y publica las herramientas MCP al sistema de herramientas del LLM.
- Todavía no se ha arrancado el backend en el PC del usuario ni se ha probado una conversación real del dispositivo.

## Atención: Xiaozhi ya tiene otro sistema de memoria

El backend oficial incluye proveedores seleccionables:
- `mem_local_short`: resume el diálogo al cerrar la conexión, usando un LLM; en modo local guarda `data/.memory.yaml`. Durante cada consulta devuelve el resumen guardado.
- `nomem`: no guarda ni consulta memoria integrada.
- También existen otros proveedores, pero no son necesarios para esta primera integración.

No conviene activar dos memorias sin decidir cómo se reparten responsabilidades. Para ZERO proponemos:
- SQLite MCP = memoria duradera y explícita (perfil, decisiones del proyecto y eventos útiles).
- Memoria integrada `nomem` = desactivada para evitar que otro resumen paralelo almacene el diálogo completo/mezclado.
- Las herramientas MCP solo guardan lo que el modelo decida enviar; el servidor MCP no transcribe audio ni guarda conversaciones por su cuenta.

Si se prefiere mantener `mem_local_short`, hay que aceptar que el proveedor integrado crea/actualiza un resumen de conversación independiente en `.memory.yaml` o en el sistema de resumen del agente. No debe describirse como equivalente a la base SQLite de ZERO.

## 1. Preparar el backend

1. Instalar/descargar el backend oficial autoalojable Xiaozhi en Windows y confirmar que arranca normalmente antes de añadir ZERO.
2. En el entorno Python que ejecuta Xiaozhi, instalar las dependencias del servidor MCP de ZERO:
   ```powershell
   python -m pip install -r C:\RUTA\xiaozhi-esp32\memory-service\requirements-dev.txt
   ```
   Es preferible usar el mismo intérprete/entorno virtual que arranca Xiaozhi. No instalar paquetes en otro Python por error.
3. Crear la carpeta de datos de memoria, por ejemplo:
   ```powershell
   New-Item -ItemType Directory -Force "$env:USERPROFILE\.zero"
   ```

## 2. Registrar el MCP stdio

El backend lee `data/.mcp_server_settings.json` dentro de la carpeta `main\xiaozhi-server\data`. El JSON tiene una propiedad raíz `mcpServers`. Añadir esta entrada dentro de ella sin borrar los otros servidores:

```json
{
  "mcpServers": {
    "ZERO-private-memory": {
      "command": "C:\\RUTA\\al\\python.exe",
      "args": [
        "C:\\RUTA\\xiaozhi-esp32\\memory-service\\mcp_server.py"
      ],
      "env": {
        "ZERO_MEMORY_DB": "C:\\Users\\USUARIO\\.zero\\memory.sqlite3"
      }
    }
  }
}
```

Reemplazar todas las rutas por las reales. Si el archivo ya contiene otros servidores, conservarlos y agregar solo la entrada ZERO. No incluir comentarios ni comas finales en JSON.

El transporte es `stdio`: Xiaozhi inicia el proceso local. No abrir puertos, no publicar SQLite en la LAN y no usar túneles públicos para esta conexión.

## 3. Configurar la memoria del agente

En la configuración del agente de Xiaozhi:
- Seleccionar el proveedor integrado `nomem` para esta primera prueba de memoria híbrida, de modo que la única memoria duradera sea la SQLite MCP de ZERO.
- No cambiar ASR, TTS, LLM, wakeword ni otros parámetros que ya estén funcionando.
- Mantener el historial de conversación en el nivel mínimo necesario para la sesión. La memoria MCP no requiere almacenar audio ni transcripciones completas.

Agregar al final del system prompt del agente una política como esta:

```text
MEMORIA DURADERA DE ZERO
Dispones de las herramientas MCP memory_search, memory_save, memory_list y memory_delete.

Antes de responder sobre preferencias estables, datos del usuario ya compartidos, decisiones anteriores o el proyecto ZERO, consulta memory_search. No afirmes recordar algo si no lo has recuperado o no está en el contexto actual.

Guarda únicamente hechos útiles para futuras conversaciones: preferencias duraderas, decisiones confirmadas, restricciones técnicas y avances importantes. No guardes salud, datos íntimos, credenciales, claves, direcciones exactas ni información sensible. No guardes conversaciones completas, transcripciones ni cada mensaje. Ante dudas, pregunta antes de guardar.

Usa categorías: profile para preferencias no sensibles, project para decisiones y estado de proyectos, episodic para eventos puntuales que probablemente deban recordarse. Resume con precisión y conserva la fecha cuando sea relevante. Si un dato corrige otro, actualiza el mismo recuerdo cuando sea posible en lugar de duplicarlo.

Si el usuario pide qué recuerdas, usa memory_list. Si pide corregir un recuerdo, localízalo y actualízalo. Antes de borrar, identifica el recuerdo exacto y pide confirmación explícita.
```

Esta política guía al modelo; no es una garantía técnica de detección de datos sensibles. La base de datos aún necesita controles adicionales antes de uso multiusuario o producción.

## 4. Prueba controlada

1. Reiniciar el backend Xiaozhi.
2. Revisar los logs de inicio y confirmar que el servicio `ZERO-private-memory` conecta y que aparecen las cuatro herramientas.
3. En una conversación de prueba, pedir que guarde un hecho ficticio y no sensible, por ejemplo: `Para esta prueba, mi color favorito es azul.`
4. Preguntar después cuál es el color favorito y comprobar que el agente consulta la herramienta antes de responder.
5. Reiniciar el backend y repetir la pregunta para comprobar persistencia.
6. Probar `memory_list` y la eliminación solo con un recuerdo ficticio, confirmando antes de borrar.

No usar datos personales reales durante la primera prueba. No compartir el archivo SQLite ni los logs si contienen información privada.

## Límites y rollback

- Esta configuración no ha sido aplicada en el PC todavía.
- No se ha validado la invocación del LLM en una sesión real.
- No hay búsqueda semántica, extracción automática determinista ni sincronización ESP32↔PC.
- Si el backend no arranca, quitar únicamente la entrada `ZERO-private-memory` de `.mcp_server_settings.json` y reiniciar Xiaozhi. El firmware del dispositivo permanece intacto.
- No cambiar el endpoint de ZERO ni flashear firmware como parte de esta prueba.
