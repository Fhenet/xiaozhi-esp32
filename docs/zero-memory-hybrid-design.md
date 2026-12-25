# ZERO — diseño de memoria híbrida

## Estado actual

Se creó un prototipo de servicio privado en `memory-service/`: API FastAPI, base SQLite persistente, autenticación por token, creación/actualización idempotente por UUID, listado, búsqueda literal y borrado. Incluye Docker Compose para ejecutarlo en una PC.

**Todavía no está conectado a Xiaozhi ni al ESP32. No flashear esta rama esperando que la memoria ya funcione en ZERO.**

## Arquitectura

1. **Servicio privado en la PC:** API autenticada y base SQLite persistente.
2. **Cola local en ZERO (pendiente):** guarda una cantidad acotada de candidatos a recuerdo y sobrevive reinicios.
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
- No hay extracción automática de recuerdos, integración de contexto con el LLM, cliente ESP32, cola offline ni sincronización todavía.
- El prototipo no tiene aún rate limiting, autorización por dispositivo, exportación ni política automática de retención; no debe considerarse producción.

## Siguiente plan

1. Identificar el backend/gateway exacto de Xiaozhi que usa el dispositivo y su punto de extensión.
2. Añadir pruebas automatizadas y endurecer el servicio.
3. Implementar el cliente de sincronización y cola persistente en el componente correcto.
4. Integrar recuperación contextual en el backend.
5. Probar PC apagada, reinicios, duplicados, desconexión, cola llena y credenciales inválidas.
6. Compilar y validar en hardware antes de cualquier integración con la rama estable.

## Criterio de aceptación

Solo se considera terminada cuando ZERO conserva pendientes tras reinicios, sincroniza sin duplicados al volver la PC, recupera recuerdos relevantes y sigue funcionando cuando el servicio no está disponible.
