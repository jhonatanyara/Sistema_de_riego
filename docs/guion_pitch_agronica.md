# Guion de presentación y demostración — Agronica

**Autores:** Jhonatan Yara Lopez y Edwin Santiago Rodriguez Daza  
**Duración:** 10 minutos de pitch + 5 minutos de demostración + preguntas

## Pitch de 10 minutos

| Minuto | Ponente / intención | Guion |
|---|---|---|
| 0:00–1:00 | Jhonatan — apertura | “¿Cuántas veces una planta recibe agua por horario y no por necesidad? Agronica explora una alternativa: medir la zona, controlar localmente y hacer visible cada decisión.” Presentar nombres, problema y alcance de POC. |
| 1:00–2:00 | Jhonatan — usuario | Describir un vivero o huerto pequeño, la rutina manual y el coste de olvidos o riego rutinario. Aclarar que son necesidades a validar con entrevistas, no resultados comerciales ya probados. |
| 2:00–3:00 | Jhonatan — propuesta de valor | Explicar sensor de humedad y luz, umbrales, modos AUTO/MANUAL y panel del navegador. La decisión crítica corre en el ESP32, no en la nube. |
| 3:00–4:00 | Jhonatan — cadena de valor | Recorrer calibración → integración → puesta en marcha → operación → mantenimiento. Mencionar servicio de instalación/capacitación y mantenimiento como hipótesis de negocio. |
| 4:00–5:00 | Edwin — arquitectura | Presentar PED, SCD, ASD, OMD, RAID y UD en la vista ISO/IEC 30141:2024. El MCU lee ADC1, ejecuta la tarea FreeRTOS y gobierna salidas. |
| 5:00–6:00 | Edwin — resiliencia | Explicar SoftAP local, modo AP+STA, funcionamiento sin Internet y reconexión STA en segundo plano. Mostrar el arranque seguro con actuadores LOW. |
| 6:00–7:00 | Edwin — seguridad funcional | Describir fail-closed ante error ADC en AUTO y tiempo continuo máximo. En campo se requieren válvula normalmente cerrada, protecciones y comprobación física; LED del POC no representa caudal. |
| 7:00–8:00 | Jhonatan — modelo de negocio | Proponer kit y puesta en marcha con mantenimiento opcional. Reconocer que costes, precio, ahorro y retorno deben determinarse con cotizaciones y piloto, no con cifras inventadas. |
| 8:00–9:00 | Jhonatan — riesgos y evaluación | Exponer calibración, instalación, actuador atascado, seguridad de red y entorno. Proponer métricas del piloto: humedad de referencia, tiempo de riego, eventos y visitas de mantenimiento. |
| 9:00–10:00 | Ambos — cierre | Resumir: automatización local, observabilidad y parada segura. Invitar a la demostración y explicar que el token y las claves Wi-Fi son datos de laboratorio, no credenciales de producción. |

## Demostración en vivo — 5 minutos, cuatro pruebas

**Preparación:** placa ESP32-C6 alimentada por USB; GPIO2/3 conectados únicamente a LED con resistencias de 220 Ω, sensores ADC si están disponibles; navegador conectado a `Agronica-Demo` en `http://192.168.4.1`. Evitar conectar válvulas, relés de red o cargas hidráulicas en esta demostración. Abrir la pestaña **Operación de la Placa**. Token de laboratorio: `AGRONICA-2026`.

| Tiempo | Prueba | Acción y resultado esperado |
|---|---|---|
| 0:00–1:00 | 1. Operación local y telemetría | Abrir **A · Datos Reales / POC**. Mostrar humedad, luz, estado de salidas, RSSI, uptime, heap y ciclos. Desconectar Internet sin apagar el AP y confirmar que `/api/status` y la página local siguen disponibles. |
| 1:00–2:15 | 2. Simulación dentro del MCU | En **B**, guardar el token; activar simulación, fijar humedad por debajo del umbral y aplicar. La tarea del MCU debe reflejar fuente SIMULADA y decidir abrir válvula en AUTO si la luz no la pausa. Elevar humedad sobre el máximo para observar cierre. |
| 2:15–3:30 | 3. Failsafe y rearme | Marcar fallo de sensor simulado y aplicar. En AUTO, esperar el siguiente ciclo: salidas cerradas, failsafe activo y error sensor incrementado. Retirar fallo, esperar sensor OK y pulsar **Rearmar failsafe**; verificar recuperación sin reiniciar la placa. |
| 3:30–5:00 | 4. RAID HTTP 401/200 y control manual | Probar acción sin token: el endpoint protegido devuelve 401 y aumenta `authFailures`. Con token válido, repetir y observar 200. Cambiar a MANUAL, activar/cerrar salida LED y devolver a AUTO; comprobar que el failsafe y el tiempo máximo siguen prevaleciendo. |

Si no hay sensores físicos, usar la simulación del MCU para demostrar la lógica. Si el AP o STA no está disponible, presentar el registro serial y explicar que la lógica de control es independiente de Internet. No afirmar que una medición relativa equivale a contenido volumétrico de agua.

## Preguntas y respuestas sugeridas

**¿Cuánto agua ahorra?**  
Todavía no hay mediciones de campo para cuantificar ahorro. El piloto comparará volumen y duración de riego contra una línea base, con sensor calibrado y condiciones documentadas.

**¿Qué pasa si se pierde Wi-Fi?**  
El control automático permanece en el microcontrolador. El SoftAP local ofrece una vía de consulta; si la red STA falla, se reintenta en segundo plano. No hay dependencia de una nube para regar.

**¿Por qué no instalarlo directamente con una válvula real?**  
El POC usa LEDs como indicadores. Una instalación real exige aislamiento y etapa de potencia adecuadas, válvula segura, fuente dimensionada, protección de transientes, caja ambiental y validación eléctrica e hidráulica.

**¿Cómo evita que un sensor defectuoso provoque riego continuo?**  
Si la lectura ADC falla en AUTO, el firmware activa el failsafe y lleva ambas salidas a LOW. Además limita el tiempo continuo de válvula. El control no detecta aún todos los fallos plausibles: la siguiente versión debe añadir redundancia y diagnóstico de sensor.

**¿Es seguro el token que se muestra?**  
No para producción. Es una credencial fija para demostrar autorización y respuesta 401. Un producto necesita identidad por dispositivo, transporte protegido, rotación/revocación y gestión segura de secretos.

## Preguntas para evaluar a otros dos equipos

1. **Equipo 1 — validación:** ¿Qué métrica, línea base y duración usarían para demostrar beneficio al usuario y separar el efecto de cambios del clima o del proceso?
2. **Equipo 2 — resiliencia:** ¿Qué funciones continúan operando sin Internet y cómo se autentican, autorizan y revocan las órdenes de control?
3. **Ambos equipos — riesgo y escala:** ¿Cuál es su modo de falla de mayor impacto, qué protección independiente del software lo mitiga y qué evidencia necesitan antes de multiplicar por diez la solución?
