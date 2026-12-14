# Vehiculos de Ascendant

## Vuelo

El ejemplo activo es shuttleFlight en g_shuttle.inc. Crea un airVehicleProfile_t por familia con los parametros de bg_airvehicle.h. Conserva velocidad y tasa de giro por instancia. La simulacion la controla el servidor.

| Ajuste | Nave de EarthFrontiers | Unidad |
|---|---:|---|
| cruise / turbo / lift | 16000 / 30000 / 6000 | unidades por segundo |
| thrust / boostThrust / liftThrust | 6800 / 10200 / 4400 | unidades por segundo al cuadrado |
| coast / liftCoast / brake | 8500 / 5100 / 18500 | unidades por segundo al cuadrado |
| yawLimit / yawAcceleration | 105 / 245 | grados por segundo y grados por segundo al cuadrado |

AirSteer recibe el error angular corto y devuelve el giro del paso. AirAccelerate recibe la entrada en ejes del mundo normalizada a longitud maxima 1 y el tiempo en segundos. ShipSweep integra el desplazamiento con barrido del casco y deslizamiento. El indicador de km/h estima 32 unidades por metro. Prueba aislada en Tools/Tests/air_vehicle_test.c.

## Casco y tripulacion

g_vehicle_damage.inc se incluye una sola vez desde g_shuttle.inc. Para otro tipo de vehiculo comparte la definicion del componente en una cabecera si se compila en otra unidad. Cada instancia conserva vehicleHull_t y una lista estable de ocupantes con -1 en plazas libres. VehicleReset vincula el casco con su entidad y perfil. Se excluyen cascos vacios y fuego aliado. Los impactos directos y las ondas convencionales entran por g_usermissile.c. directVehicleHit evita contar dos veces la misma explosion contra el casco golpeado.

El perfil shuttleHull admite 120000 de energia. Perder el 100 % del casco transmite en total hasta un 35 % de la vida maxima de cada ocupante si permanece dentro durante todos los impactos, salvo protecciones y redondeo. Si llega a cero, ShipWreck evacua, oculta el modelo, espera 90000 ms y usa VehiclePadClear. Si hay bloqueo vuelve a comprobar cada segundo.

El motor reserva lockedTarget para indices de cliente. G_VehicleLock asigna un ocupante enemigo como referencia y G_VehicleAim dirige el ataque al centro del casco. Para otros modelos adapta el registro de ocupantes, la busqueda de casco y la salida segura. En la entidad de la nave, otherEntityNum2 guarda el ocupante de referencia mas uno, angles2[0] la rapidez, angles2[1] la integridad en porcentaje y time el instante de destruccion. Reservar esos campos solo para vehiculos compatibles. CG_VehicleSmoke usa el eje del modelo y acepta distancia de la salida de humo, altura y escala. El humo empieza al 65 % y se intensifica por debajo del 30 %.

Mantener EarthFrontiers_naves.pk3 y Ascendant_FlightAudio.pk3 con las tres QVM y el cliente Windows. El perfil nuevo no modifica el BSP. La ficha Vehiculos de ui_move_list.inc lee asignaciones reales y usa Game/ascendant_localization.h.

## Audio, mira y agua
Guardar motores bajo sound/vehicles/ para usar el control s_vehicleVolume (0 a 1, por defecto 0.8). El arranque local y el bucle del piloto usan el mismo nivel en ambos canales del mezclador SDL. Con developer y s_show 2 se puede comprobar el nivel del bucle. El resto de efectos sigue en s_volume y la musica en s_musicvolume.
Al integrar otro vehiculo, registrar la condicion de ocupacion en CG_VehicleView de cg_draw.c. En CG_General, invocar CG_VehicleWake(cent,radio,base,techo) con las dimensiones en unidades de mundo relativas al origen, solo en el modelo exterior activo. Se usan las posiciones interpoladas y las superficies CONTENTS_WATER. La espuma, las salpicaduras y las ondas son efectos locales. El BSP y las reglas de colision no cambian.

## Capsulas monoplaza de EarthFrontiers

Mantener EarthFrontiers_pods.pk3 junto a los paquetes de naves y audio. G_AttackPodInit se llama una sola vez desde g_main, despues de G_ShuttleInit. Su implementacion vive en g_attackpods.inc, incluido desde g_shuttle.inc para reutilizar controles, casco y evacuacion. El primer puesto esta en West City, en -137910 6750 1410. No se suman entidades a los ocho emplazamientos.

- POD_MODEL 27493. otherEntityNum identifica el puesto 0 a 7 y otherEntityNum2 es piloto + 1, con cero para vacio. stVehicleType 120 a 127. La velocidad vectorial viaja en pos.trDelta. Los datos de casco y velocidad escalar siguen el convenio de nave.
- F o JOY4 abre y cierra en 1.2 s. La salida comprueba el desplazamiento local de tag_exit y ocho alternativas. No interpolar el fotograma 13 de vuelo con la apertura. Usar -54 para la base fisica y -55 para la visual, evitando el contacto exacto con el plano del suelo.
- Movimiento de precision con direcciones y subir/bajar. Mantener salto 700 ms inicia SOAR dirigido por la mirada. La velocidad usa potencia liberada, velocidad de la forma, estado de salud, factor 5.8 y turbo opcional x1.5. El control de guardia frena. J o JOY7 alterna vista exterior e interior. La cabina usa tag_eye y oculta el aura local.
- CG_PodPilot ancla la pose en tag_pilot. CG_SeatPose gira subarboles del esqueleto IQM para las piernas y los brazos. Los MD3 segmentados usan tag_torso. CG_PodAura toma el perfil SOAR del modelo y el color del tier, salvo color personalizado. Ajustar la envolvente al casco solo en soarPodPass. Las estelas dependen de la capa de perfil. 
- Perfil inicial de 42000, fraccion de dano al piloto 0.35 y reaparicion tras 90000 ms, con reintento cada segundo si la plataforma esta ocupada.

## Descapotables de EarthFrontiers

G_SkycarInit conserva la llamada en g_main.c y las doce posiciones de g_skycars.inc. La implementacion ahora se incluye desde g_shuttle.inc. Requiere EarthFrontiers_skycars.pk3. Usar cliente y QVM compatibles con AIR_RIDING.

- F o JOY4 junto al vehiculo teletransporta a la primera plaza disponible. El conductor va delante a la izquierda. Hasta tres aliados con orden de seguimiento pueden subir si estan a menos de 1350 unidades y con linea de vision. Si el piloto sale, se ofrece el control al primer pasajero humano. J o JOY7 alterna vista desde el asiento y seguimiento exterior.
- SKY_MODEL 27494 identifica al padre. Las cuatro plazas se transmiten como indice de cliente mas uno en generic1 y origin2[0..2]. Cero indica plaza vacia. stVehicleType toma valores 130 a 177 para doce autos de cuatro plazas. SKY_CLIP 27495 identifica las dos cajas vinculadas mediante ownerNum. Se retiran los solidos iniciales antes de ocupar el vehiculo y se barren las cajas delanteras y traseras durante el giro y la traslacion. Los impactos sobre ambas pertenecen al mismo casco.
- carFlight usa bg_airvehicle.h. Crucero 7200, turbo 13800, ascenso 3600 en unidades por segundo. carHull inicia con 62000, transmite una fraccion de 0.35 a tripulantes y reaparece a los 90 segundos si hay sitio libre.
- CG_SeatRider y CG_SeatPose se comparten con las capsulas. CG_CarJets usa cuatro anclajes tag_jet y conos de color animados en el eje -X. El plano 0 conserva sombra y el 1 corresponde a vuelo. No se modifican modelos ni animaciones de combate.

## Camara exterior

En la pagina 8/8 se ajusta un perfil compartido, independiente de la cabina. Los valores iniciales de cg_vehicleCameraRange, Height, Slide, Angle, Pitch y Fov (todos con el prefijo cg_vehicleCamera) son 100, 0, 0, 0, 0 y 88. Range al 100% mantiene 308 unidades para el descapotable, 265 para la capsula, 4200 para la nave y 350 para el auto de WestCity. Height y Slide son porcentajes de la distancia resultante. Los vehiculos nuevos pueden usar CG_VehicleFraming con su propio pivote y distancia, y CG_VehicleChase si tienen cabina de respaldo y margen de casco.
