# ZERO — diseño de memoria híbrida

## Estado actual

Se creó un prototipo de servicio privado en `memory-service/`: API FastAPI, base SQLite persistente, autenticación por token, creación/actualización idempotente por UUID, listado, búsqueda literal y borrado. Incluye Docker Compose para ejecutarlo en una PC.

**El servicio REST todavía no está conectado al backend conversacional ni al ESP32. Las herramientas MCP del firmware sí están agregadas y la compilación de la rama pasó en GitHub Actions (run 51848244286), pero aún no se validó el funcionamiento físico ni la integración contextual completa. No flashear esta rama esperando que la memoria híbrida ya funcione en ZERO.**

## Implementación parcial en firmware (rama de desarrollo)

Se agregaron herramientas MCP locales para ZERO: `self.memory.save`, `self.memory.list`, `self.memory.search` y `self.memory.delete`. Guardan registros pequeños en NVS y sobreviven reinicios. El almacenamiento está acotado deliberadamente a los seis recuerdos más recientes, con hasta 360 caracteres por recuerdo, para evitar consumir la flash con historiales extensos. La herramienta de borrado opera por slot; antes de borrar hay que listar y confirmar el registro.

Estas herramientas se ejecutan cuando el backend de Xiaozhi está conectado y puede invocarlas. No habilitan conversación por voz sin Internet ni proporcionan por sí solas sincronización con la PC. La compilación de esta integración en ESP-IDF pasó en GitHub Actions (run 51848244286). Esto valida compilación, no el funcionamiento en hardware ni que el LLM del backend invoque las herramientas.

## Arquitectura

1. **Servicio privado en la PC:** API autenticada y base SQLite persistente.
2. **Cola local en ZERO (pendiente):** guarda candidatos pendientes de sincronización con UUID y sobrevive reinicios. La NVS actual almacena recuerdos locales, pero todavía no implementa cola de sincronización.
3. **Sincronización (pendiente):** envía registros con UUID idempotente y solo los retira de la cola tras confirmación.
4. **Integración backend Xiaozhi (pendiente):** el backend conversacional decide qué recordar y cuándo recuperar contexto. El firmware de este repositorio no es ese backend.

## Categorías

- Perfil y preferencias (`profile`)
- Recuerdos episódicos (`episodic`)
- Proyectos (`project`)
- Recuperación contextual en el backend (pendiente)

## Privacidad

- No guardar audio ni transcripciones completas por defecto.
- Guardar solo información útil y duradera; excluir datos sensibles salvo petición explícita.
- Token aleatorio de alta entropía (mínimo 32 caracteres).
- El contenedor publica el puerto solo en loopback (`127.0.0.1`) inicialmente. Para acceso remoto se necesitará VPN privada o proxy TLS y firewall; no exponer HTTP plano a Internet.
- Permite listar, actualizar y borrar recuerdos.
- No exponer el servicio directamente a Internet.

## Límites

- La búsqueda actual es por palabras clave, no semántica.
- No hay extracción automática de recuerdos ni integración de contexto con el LLM. Las herramientas locales MCP ya existen en la rama, pero todavía falta la cola offline de sincronización y el cliente autenticado ESP32.
- El prototipo no tiene aún rate limiting, autorización por dispositivo, exportación ni política automática de retención; no debe considerarse producción.

## Siguiente plan

1. Confirmar si el usuario seguirá con el servicio público xiaozhi.me o podrá usar el backend autoalojado. En el backend autoalojable oficial se verificaron herramientas MCP del dispositivo, MCP endpoints externos y proveedores de memoria.
2. Añadir pruebas automatizadas y endurecer el servicio.
3. Implementar el cliente de sincronización y cola persistente en el componente correcto.
4. Integrar recuperación contextual en el backend.
5. Probar PC apagada, reinicios, duplicados, desconexión, cola llena y credenciales inválidas.
6. Compilar y validar en hardware antes de cualquier integración con la rama estable.

## Criterio de aceptación

Solo se considera terminada cuando ZERO conserva pendientes tras reinicios, sincroniza sin duplicados al volver la PC, recupera recuerdos relevantes y sigue funcionando cuando el servicio no está disponible.
