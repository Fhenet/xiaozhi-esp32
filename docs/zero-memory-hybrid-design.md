# ZERO — diseño de memoria híbrida

## Objetivo

Añadir memoria persistente a ZERO sin modificar ni poner en riesgo el firmware estable. Esta rama parte de `zero-assets-nine-emotions-volume100`; la rama estable debe permanecer intacta.

## Decisión de arquitectura

La memoria tendrá dos niveles:

1. **Bandeja local de recuerdos pendientes en ZERO.** Guarda de forma acotada los eventos o candidatos a recuerdo mientras el servidor privado no está disponible. Debe sobrevivir a reinicios y usar escritura segura (archivo temporal, validación y sustitución atómica cuando la plataforma lo permita).
2. **Memoria privada ampliada en una PC del usuario.** Un servicio local autenticado guarda recuerdos duraderos y permite buscarlos. Cuando la PC vuelve a estar disponible, ZERO sincroniza los elementos pendientes y recibe confirmación antes de descartarlos de la cola.

## Comportamiento sin conexión

- ZERO continúa funcionando con Xiaozhi cuando la PC está apagada.
- Los elementos pendientes se almacenan localmente con tamaño y cantidad máximos configurables.
- Si se llena la cola, no se sobrescriben silenciosamente recuerdos confirmados: se aplica una política explícita de retención y se informa del límite.
- Al reconectar, la sincronización es idempotente: reintentar un envío no debe duplicar recuerdos.
- La memoria local es limitada. No se guardarán conversaciones completas indefinidamente en la flash del ESP32.

## Clases de memoria

- **Perfil y preferencias:** datos estables y útiles para personalizar respuestas.
- **Episódica:** hechos puntuales que probablemente serán útiles más adelante.
- **Proyectos:** decisiones, estado, tareas pendientes y contexto de proyectos.
- **Contextual:** recuperación de recuerdos relevantes para la consulta actual.

## Privacidad y control

- No registrar audio ni transcripciones completas por defecto.
- Guardar solo recuerdos útiles y duraderos, con reglas para excluir datos sensibles salvo petición explícita.
- Autenticar cada dispositivo y proteger el transporte con TLS.
- La PC debe aceptar conexiones solo desde dispositivos autorizados; no exponer el servicio directamente a Internet.
- Incluir comandos para consultar, corregir y olvidar recuerdos.
- Permitir exportar y borrar la base de datos privada.

## Límites y dependencias

El firmware de este repositorio implementa el dispositivo Xiaozhi y su servidor MCP de herramientas; por sí solo no contiene el servicio conversacional/backend que decide qué recordar ni el servicio de base de datos. Por eso esta rama **no afirma que la memoria ya esté implementada**. Para completar el sistema habrá que integrar un servicio privado en la PC y un punto de integración compatible con el backend/gateway Xiaozhi. El MCP del dispositivo no debe confundirse con un almacén de memoria.

Además, si la PC está apagada, ZERO puede poner en cola datos o candidatos acotados, pero la extracción semántica y la búsqueda avanzada dependerán de los componentes disponibles en ese momento. No se promete memoria conversacional ilimitada sin conexión.

## Plan de implementación

1. Identificar el backend/gateway Xiaozhi concreto usado por la instalación y sus puntos de extensión; no asumir que basta con cambiar el firmware.
2. Definir el contrato de API, autenticación, formato de recuerdos, límites y confirmaciones de sincronización.
3. Implementar primero el servicio privado para PC con almacenamiento persistente, búsqueda, exportación y borrado.
4. Implementar en una rama separada del firmware la cola local acotada y la sincronización autenticada.
5. Probar PC apagada/encendida, reinicios durante sincronización, duplicados, cola llena, credenciales inválidas y pérdida de red.
6. Compilar y validar en hardware antes de considerar cualquier integración con la rama estable.

## Criterio de aceptación

La memoria solo se considerará lista cuando ZERO pueda conservar recuerdos pendientes tras reinicios, sincronizarlos sin duplicados al volver la PC, recuperar recuerdos relevantes desde el servicio privado y seguir funcionando normalmente cuando ese servicio no esté disponible.
