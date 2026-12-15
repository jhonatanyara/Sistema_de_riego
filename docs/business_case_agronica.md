# Agronica — Business Case y Construction Viewpoint

**Autores:** Jhonatan Yara Lopez y Edwin Santiago Rodriguez Daza  
**Marco de arquitectura:** ISO/IEC 30141:2024, §6.3 Business Viewpoint  
**Versión:** prototipo universitario ESP-IDF 6.1.1

## 1. Resumen ejecutivo

Agronica es un sistema de riego inteligente centrado en el control local de una zona de cultivo. Mide humedad del sustrato y luminosidad, compara las lecturas con límites configurables y activa una salida de válvula solo cuando la condición lo justifica. El prototipo presenta los datos en una página web alojada en la memoria Flash del ESP32. No requiere nube, CDN ni aplicación móvil instalada. Un punto de acceso Wi-Fi propio permite consultar y operar el equipo aun cuando no exista Internet.

La oportunidad que aborda es concreta: en pequeños huertos, viveros e invernaderos educativos, el riego manual depende de disponibilidad y memoria del operador. El exceso o la falta de agua puede perjudicar plantas y consumir recursos. Agronica propone automatizar una decisión repetitiva y dejar al usuario una interfaz comprensible, con modo manual, telemetría y mecanismos de parada segura. La propuesta no afirma ahorros ni incrementos de productividad antes de medirlos con un piloto.

El alcance actual es una prueba de concepto (POC): dos entradas ADC se convierten en porcentajes relativos, una tarea FreeRTOS toma decisiones cada 500 ms, y dos GPIO indican válvula y dosificador. Para una demostración segura, las salidas deben conectarse a LED con resistencia; el empleo de cargas hidráulicas o de red eléctrica queda fuera de este montaje. Se incluye un modo de simulación ejecutado por el propio MCU, útil para repetir escenarios sin depender de sensores ni nube.

## 2. Contexto, necesidad y oportunidad

Los equipos pequeños suelen combinar observación manual, temporizadores simples y componentes heterogéneos. Un temporizador no conoce la humedad presente; un tablero remoto dependiente de Internet deja de ser útil durante una interrupción de conectividad. El productor necesita una regla predecible, la posibilidad de detenerla y una señal clara si el sistema detecta algo anómalo.

El usuario primario es el responsable de un cultivo de pequeña escala que valora facilidad de instalación, operación local y mantenimiento reparable. Como usuarios secundarios se consideran docentes y estudiantes que necesitan explicar el ciclo sensor-decisión-actuador, y técnicos que calibran o reemplazan componentes. No se presupone que los umbrales genéricos sean agronómicamente adecuados: cada especie, sustrato y etapa de crecimiento requiere calibración y validación por una persona competente.

La oportunidad comercial debe evaluarse mediante entrevistas con productores, observación de rutinas de riego, comparación de soluciones disponibles y pruebas de disposición a pagar. Agronica puede comenzar como un kit de control y acompañamiento de instalación, sin prometer que sustituye el conocimiento del productor. La propuesta de valor inicial es reducir tareas repetitivas y hacer observable cuándo y por qué se activó una salida.

## 3. Propuesta de valor y experiencia del servicio

El valor se organiza en cuatro resultados verificables:

1. **Control oportuno:** umbrales de humedad con histéresis evitan conmutaciones innecesarias; la luz alta puede pausar el riego según configuración.
2. **Intervención humana:** el usuario selecciona AUTO o MANUAL, modifica parámetros dentro de rangos y consulta las salidas.
3. **Continuidad local:** el controlador ejecuta la política de riego dentro del ESP32. El SoftAP Agronica-Demo ofrece una dirección fija local, independientemente de que la estación se conecte a un router.
4. **Degradación segura:** una falla ADC reconocida en AUTO o una apertura que exceda el máximo configurado lleva las salidas a LOW y activa el failsafe. El operador debe eliminar la causa y rearmar explícitamente.

La cadena de valor empieza con selección y calibración del sensor según sustrato, continúa con integración eléctrica segura y configuración, y finaliza con operación y mantenimiento. El blueprint del servicio se resume así:

| Etapa | Usuario | Interfaz / evidencia | Operación interna | Punto de soporte |
|---|---|---|---|---|
| Preparación | Elige cultivo y zona | Guía de cableado y límites iniciales | Selección de sensores y montaje | Validación de alimentación y aislamiento |
| Puesta en marcha | Conecta POC y accede al AP | Estado del sensor y prueba de LED | Arranque con salidas cerradas, ADC y Wi-Fi | Diagnóstico de cableado |
| Uso normal | Supervisa lecturas o ajusta modo | Dashboard con estado y salud | Tarea local cada 500 ms | Calibración según sustrato |
| Incidente | Revisa alarma y corrige causa | Failsafe y contadores visibles | Salidas LOW y contador de fallos | Inspección física antes del rearme |
| Mejora | Reporta resultados del piloto | Historial de observaciones | Ajustes y versiones controladas | Soporte, reemplazo y revisión de seguridad |

## 4. Modelo de negocio y viabilidad

La hipótesis inicial combina venta de un kit (controlador, sensores y elementos de interfaz), servicio de instalación y capacitación, y mantenimiento periódico opcional. Para usuarios educativos, puede ofrecerse como plataforma de laboratorio con prácticas de instrumentación, redes y control. Los canales potenciales son integradores agrícolas locales, programas de extensión, instituciones educativas y venta directa de kits. Son hipótesis de validación, no acuerdos comerciales existentes.

Los principales costes son electrónica y ensamble, caja y conectores adecuados al ambiente, fuentes y protecciones, calibración, instalación, soporte, logística y garantía. Antes de fijar precio se deben cotizar componentes equivalentes, medir tiempo de instalación, modelar fallos y reemplazos, y establecer quién responde ante una válvula trabada o un cultivo afectado. El POC no permite estimar retorno sobre inversión, ahorro de agua ni coste de ciclo de vida porque todavía no hay datos de campo.

Un piloto debería medir, como mínimo, humedad de referencia frente a lecturas del sensor, tiempo efectivo de riego, activaciones por día, fallos y desconexiones, intervenciones del operador y consumo energético. Debe compararse con una línea base de riego manual o existente durante un periodo y condiciones documentadas. La decisión de escalar se toma con resultados reproducibles y revisión agronómica, eléctrica y de seguridad.

## 5. Riesgos, restricciones y criterios de éxito

| Riesgo / supuesto | Consecuencia | Mitigación y evidencia requerida |
|---|---|---|
| Sensor no calibrado, degradado o instalado de forma incorrecta | Riego insuficiente o excesivo | Calibración por sustrato, inspección periódica y prueba de plausibilidad; incorporar sensores redundantes antes de producción |
| Válvula atascada o relé soldado | Inundación o imposibilidad de riego | Válvula normalmente cerrada, corte independiente, protección eléctrica y prueba de fallo del actuador |
| Exposición ambiental | Corrosión, cortocircuito y lecturas erráticas | Envolvente, prensaestopas, protección contra transientes y ensayo ambiental apropiado |
| Credenciales de demostración | Acceso no autorizado a controles | Cambiar credenciales por dispositivo, autenticación robusta, autorización, TLS donde aplique y gestión segura de claves |
| Pérdida o corrupción de configuración | Control inadecuado | Valores seguros validados, versionado y recuperación documentada |
| Dependencia de un solo MCU | Punto único de fallo | Supervisión independiente en sistemas críticos y procedimientos manuales de emergencia |

El éxito del POC se define por resultados observables: compilación reproducible para ESP32-C6, control local sin nube, salidas LOW durante el arranque, validación de entradas, respuesta de failsafe demostrable, acceso AP+STA, interfaz servida desde Flash y pruebas HTTP autenticadas. El éxito de producto requerirá además ensayos de campo, cumplimiento regulatorio, análisis de amenazas, mantenibilidad y evidencia cuantitativa.

## 6. Seguridad, sostenibilidad y evolución

La arquitectura sigue el principio de control en el borde y limita las funciones de red a configuración, observación y órdenes manuales autorizadas. El contador de intentos de autorización se conserva en NVS con un mutex dedicado. Sin embargo, la clave Bearer del demo es compartida y estática: sirve para observar el contrato HTTP, no para proteger un despliegue. Los siguientes incrementos deben contemplar identidad por dispositivo, rotación y revocación, protección de transporte, actualización OTA validada, auditoría de cambios y endurecimiento del servicio web.

Desde sostenibilidad, medir y regar con necesidad puede evitar desperdicio, pero este beneficio se tratará como hipótesis hasta compararlo con datos de campo. Se priorizarán sensores reemplazables, documentación de componentes, reparación y disposición responsable de baterías y electrónica. El usuario conservará control manual y acceso a procedimientos ante fallas.

## 7. Construction Viewpoint — IoT System Pattern

| Patrón | Papel arquitectónico | Implementación en Agronica | Límite del POC |
|---|---|---|---|
| **PED — Physical Entity Device** | Entidad física observada y afectada | Zona de cultivo, sustrato, plantas y circuito hidráulico | Una zona representativa; no modela parcela completa |
| **SCD — Sensing & Control Device** | Adquisición, lógica y coordinación | ESP32-C6 por defecto; ADC1 one-shot; tarea FreeRTOS cada 500 ms; mutex para estado compartido | Porcentajes ADC no son unidades agronómicas calibradas |
| **ASD — Actuator Smart Device** | Ejecución de acción física | GPIO2/GPIO3 en C6, GPIO25/GPIO26 en ESP32; LED en POC y relé optoaislado en integración real | LED no representa caudal ni confirma apertura física |
| **OMD — Operations & Management Device** | Observación y gestión de operación | Dashboard web offline, endpoints de estado, RSSI, uptime, heap, fallos, ciclos y duración | Sin almacenamiento histórico de series ni gestión multiusuario |
| **RAID — Resource Access & Identity** | Identidad, autorización y acceso a recursos | Token Bearer para actuadores y API de escritura; fallos 401 persistidos en NVS | Token estático sin TLS: solo demostración; no habilitar en producción |
| **UD — User Device** | Interfaz del operador | Navegador en teléfono o portátil conectado al SoftAP o LAN | No existe app nativa ni servicio en nube |

Los patrones describen responsabilidades y relaciones, no una certificación. La ruta de datos principal es sensor → SCD → decisión de control → ASD; las observaciones se publican desde el SCD al OMD y se consumen mediante un UD. Las órdenes de usuario pasan por RAID antes de alterar parámetros o salidas manuales. Un diseño de campo deberá añadir confirmación independiente del estado físico del actuador.
