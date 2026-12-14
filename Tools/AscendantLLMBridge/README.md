# Ascendant LLM Bridge

## Idiomas del puente (2026-10-15)

El puente normaliza etiquetas EN/ES/PT y los nombres enviados por el juego:
`ingles`, `espanol` y `portugues`. Acepta también variantes regionales como
`en-US` y `pt-BR`. El idioma se obtiene de cada solicitud, no de una variable
global ni del idioma de la interfaz.

Portugués incluye instrucciones, personalidad/canon de los diez personajes,
contextos de evento y respuestas de protección/parentesco/identidad. Estos
datos están en `ascendant_portuguese.py`, que debe permanecer junto al puente.
No cambia proveedor, modelo, claves, configuración ni transporte RCON.

El `game.qvm` actualizado el 2026-10-15 incluye también bancos, detección y
preferencia nativos PT. Selecciona Português en Idioma inicial bots (independiente
del idioma de la interfaz) y reinicia el juego para cargar el módulo actualizado.
El puente no garantiza el idioma producido por un modelo real; esa comprobación
requiere una prueba con el proveedor elegido.

Pruebas locales sin API, servidor ni lectura de configuración (Python 3.10+):

```text
python -m unittest -v test_bridge_languages
python ascendant_llm_bridge.py --self-test
```

Puente opcional entre el chat de ZEQ2: Ascendant y una API compatible con
OpenAI Responses. No controla movimiento ni combate. Si esta cerrado, falla o
tarda demasiado, el bot usa automaticamente su dialogo local.

Dispone de tres lanzadores:

- `Start Local AI.bat`: IA generativa gratuita con Ollama en este equipo.
- `Start Real AI.bat`: API pagada de OpenAI.
- `Start Bridge.bat`: respuesta fija de diagnostico.

## Seguridad

- `game.qvm` no contiene claves ni realiza conexiones a Internet.
- La clave de API y la clave RCON solo existen como variables del proceso.
- El servidor valida el numero de solicitud y el bot antes de aceptar texto.
- La respuesta externa se limpia y no puede ejecutar una lista de comandos.

## Primera prueba sin API

1. En la consola del juego local configura una clave temporal y habilita el puente:

   ```text
   /set rconPassword prueba-ascendant-local
   /set g_ascendantLLM 1
   ```

2. Reinicia el mapa:

   ```text
   /map_restart
   ```

3. Abre `Start Bridge.bat` con doble clic. La primera vez creara
   `config.json` automaticamente y te pedira la misma clave RCON temporal.

4. Si moviste la instalacion del juego, corrige `log_path` dentro de
   `config.json` para que apunte a su `stderr.txt`.

Como alternativa, tambien puedes iniciar el puente desde una consola:

   ```bat
   set ASCENDANT_RCON_PASSWORD=prueba-ascendant-local
   "Start Bridge.bat"
   ```

5. Habla directamente con un bot. Con `"provider": "mock"`, respondera con una
   linea de prueba. Si el puente no responde, tras unos doce segundos aparecera la
   respuesta local normal.

El mensaje `[OK]` significa que el juego confirmo la orden RCON. Si la partida
esta cerrada, el puerto no coincide o la clave es incorrecta, el puente mostrara
un `[AVISO]` concreto en vez de afirmar que la respuesta fue entregada.

> Reinicia el mapa despues de cambiar `g_ascendantLLM` si la VM ya estaba iniciada.

## Activar la IA real

1. Abre `Start Real AI.bat`.
2. Escribe la clave RCON temporal del juego.
3. Pega tu clave de OpenAI cuando la solicite. La clave no se muestra ni se
   guarda y desaparece al cerrar el puente.
4. Habla con un bot. El modo real usa por defecto `gpt-5.6-luna`, razonamiento
   `none` y un limite breve pensado para dialogo dentro del juego.

`Start Bridge.bat` conserva siempre la prueba local indicada por `mock` en
`config.json`. `Start Real AI.bat` fuerza la API solo durante esa ejecucion, de
modo que abrir el lanzador de prueba no genera consumo accidental.

Nunca guardes la clave real dentro de `config.json`, un `.cfg`, el juego o el
repositorio distribuido.

## Usar IA local gratuita con Ollama

1. Instala Ollama para Windows.
2. Descarga una sola vez el modelo recomendado:

   ```bat
ollama pull qwen3:4b-instruct
   ```

3. Deja Ollama abierto y ejecuta `Start Local AI.bat`.
4. Escribe la clave RCON temporal y espera el mensaje `Modelo local listo`.
5. Habla con un bot dentro del juego.

El modelo recomendado prioriza seguimiento de instrucciones, conversacion en
espanol y coherencia de personaje. El puente conserva los ultimos tres turnos
de cada conversacion mientras permanece abierto. Tambien aporta hechos canonicos
de familia, aliados y rivales para evitar que el modelo improvise esas relaciones.
Si el juego envia el perfil generico `default/Equilibrado`, el puente reconoce
el personaje por el nombre real del bot. Actualmente conoce Goku, Vegeta,
Piccolo, Freezer, Gohan, Goten, Trunks, Majin Buu, Krillin y Cell.
La preparacion inicial usa un dialogo realista para que la primera respuesta del
juego no pague por segunda vez el coste de cargar el contexto.

Los bots tambien distinguen cuando el hablante es otro bot. Todos recuerdan el
ultimo mensaje de bot que recibieron y, en eventos que admiten conversacion, un
solo interlocutor puede responder usando el texto exacto y la identidad de quien
hablo. La replica no abre otra replica, evitando conversaciones infinitas y
saturacion del chat. Sin el puente, se conserva una respuesta local breve.

Cada mensaje autónomo conserva además el suceso confirmado que lo originó:
transformación propia o rival, victoria, recuperación, petición de ayuda,
descanso de ronda o final de partida. El modelo recibe ese dato por separado
del texto, por lo que no necesita adivinar qué ocurrió ni inventar acciones.

La API local se usa en `http://127.0.0.1:11434`; no requiere clave, saldo ni
conexion a Internet despues de descargar el modelo. El modelo permanece listo
durante 30 minutos para reducir la demora entre mensajes. La respuesta local
normal del juego se conserva como respaldo si Ollama falla.

## Diagnostico

Ejecuta esta comprobacion sin abrir el juego con Python 3 o con el Python de
Blender:

```bat
"C:\Program Files\Blender Foundation\Blender 4.2\4.2\python\bin\python.exe" ascendant_llm_bridge.py --self-test
```

El puente muestra `[OK]` cuando el servidor acepta una respuesta. Un `[AVISO]`
no bloquea la partida: significa que el bot conservara su respuesta local.

El puente puede permanecer abierto durante `map_restart`: las solicitudes que
vuelven a comenzar desde el numero 1 no se descartan.
