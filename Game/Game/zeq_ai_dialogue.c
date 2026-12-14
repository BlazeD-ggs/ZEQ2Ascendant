#include "g_local.h"
#include "zeq_ai_dialogue.h"
#include "zeq_ai_personality.h"
#include "zeq_ai_main.h"
#include "zeq_ai_team.h"
#include "zeq_ai_order_rules.inc"
#include "zeq_ai_social_policy.h"

#define G_Printf ZEQ_AI_DebugPrintf

/*
 * G_Say esta implementada en g_cmds.c.
 */
void G_Say(
	gentity_t *ent,
	gentity_t *target,
	int mode,
	const char *chatText
);

#define ZEQ_AI_DIALOGUE_ARRAY_COUNT( array ) \
	( (int)( sizeof( array ) / sizeof( array[0] ) ) )

#define ZEQ_AI_DIALOGUE_HELP_DURATION 30000

#define ZEQ_AI_DIALOGUE_COOLDOWN 5000
#define ZEQ_AI_DIALOGUE_AUTONOMOUS_COOLDOWN 5500
#define ZEQ_AI_DIALOGUE_BREAK_CHAT_INTERVAL 3200
#define ZEQ_AI_DIALOGUE_AMBIENT_FIRST_MIN 9000
#define ZEQ_AI_DIALOGUE_AMBIENT_FIRST_RANGE 9000
#define ZEQ_AI_DIALOGUE_AMBIENT_MIN_INTERVAL 30000
#define ZEQ_AI_DIALOGUE_AMBIENT_INTERVAL_RANGE 20000
#define ZEQ_AI_DIALOGUE_AMBIENT_GLOBAL_GAP 18000
#define ZEQ_AI_DIALOGUE_AMBIENT_MAX_DISTANCE 32768.0f
#define ZEQ_AI_DIALOGUE_OBSERVER_DISTANCE 6000.0f
#define ZEQ_AI_LLM_FALLBACK_DELAY 15000
#define ZEQ_AI_LLM_MIN_REPLY_DELAY 250
#define ZEQ_AI_LLM_MAX_REPLY_DELAY 3000
#define ZEQ_AI_LLM_MAX_HEX_TEXT ( ( MAX_SAY_TEXT * 2 ) + 1 )

typedef enum {
	ZEQ_AI_DIALOGUE_GENERIC = 0,
	ZEQ_AI_DIALOGUE_GREETING,
	ZEQ_AI_DIALOGUE_CHALLENGE,
	ZEQ_AI_DIALOGUE_INSULT,
	ZEQ_AI_DIALOGUE_ACKNOWLEDGEMENT,
	ZEQ_AI_DIALOGUE_STATUS,
	ZEQ_AI_DIALOGUE_MEMORY
} zeqAIDialogueIntent_t;

typedef enum {
	ZEQ_AI_DIALOGUE_CONTEXT_NORMAL = 0,
	ZEQ_AI_DIALOGUE_CONTEXT_COMBAT,
	ZEQ_AI_DIALOGUE_CONTEXT_RECOVERY,
	ZEQ_AI_DIALOGUE_CONTEXT_INJURED
} zeqAIDialogueContext_t;

typedef enum {
	ZEQ_AI_DIALOGUE_LANGUAGE_SPANISH = 0,
	ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH = 1,
	ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE = 2
} zeqAIDialogueLanguage_t;
static const char *ASC_FollowResponse(zeqAIDialogueLanguage_t language,int variant);
static int ascHelpUntil[MAX_CLIENTS],ascHelpSession[MAX_CLIENTS],ascHelpSpawn[MAX_CLIENTS];
qboolean ZEQ_AI_DialogueHelpActive(gentity_t *bot) {
	int n=(int)(bot-g_entities);
	return n>=0 && n<level.maxclients && bot->client && bot->inuse
		&& bot->client->pers.connected==CON_CONNECTED && !(bot->client->ps.bitFlags&(isDead|isUnconcious))
		&& level.time<ascHelpUntil[n] && bot->client->pers.enterTime==ascHelpSession[n]
		&& bot->client->ps.persistant[PERS_SPAWN_COUNT]==ascHelpSpawn[n];
}

typedef struct {
	const char **generic;
	int genericCount;
	const char **greeting;
	int greetingCount;
	const char **challenge;
	int challengeCount;
	const char **insult;
	int insultCount;
	const char **acknowledgement;
	int acknowledgementCount;
	const char **status;
	int statusCount;
	const char **combat;
	int combatCount;
	const char **recovery;
	int recoveryCount;
	const char **injured;
	int injuredCount;
} zeqAIDialogueBank_t;

typedef enum {
	ZEQ_AI_DIALOGUE_EVENT_NONE = 0,
	ZEQ_AI_DIALOGUE_EVENT_TRANSFORMED,
	ZEQ_AI_DIALOGUE_EVENT_RIVAL_TRANSFORMED,
	ZEQ_AI_DIALOGUE_EVENT_VICTORY,
	ZEQ_AI_DIALOGUE_EVENT_RECOVERY,
	ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_START,
	ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_END,
	ZEQ_AI_DIALOGUE_EVENT_CRITICAL,
	ZEQ_AI_DIALOGUE_EVENT_ALLY_DOWN,
	ZEQ_AI_DIALOGUE_EVENT_RIVAL_DOWN,
	ZEQ_AI_DIALOGUE_EVENT_WITNESS_TRANSFORM
} zeqAIDialogueEvent_t;

typedef enum {
	ZEQ_AI_AMBIENT_TRAINING = 0,
	ZEQ_AI_AMBIENT_RIVALRY,
	ZEQ_AI_AMBIENT_TEAMWORK,
	ZEQ_AI_AMBIENT_POWER,
	ZEQ_AI_AMBIENT_COUNT
} zeqAIAmbientTopic_t;

typedef struct {
	const char **transformed;
	int transformedCount;
	const char **rivalTransformed;
	int rivalTransformedCount;
	const char **victory;
	int victoryCount;
	const char **recovery;
	int recoveryCount;
} zeqAIDialogueEventBank_t;

/*
 * Las frases se mantienen sin tildes para conservar compatibilidad
 * con la fuente y el compilador QVM de r1536.
 */
static const char *zeqAIGokuGeneric[] = {
	"Que tecnica te gustaria practicar?",
	"Cada rival me ensena algo nuevo.",
	"Podemos aprender uno del otro.",
	"Tambien podemos entrenar sin competir.",
	"Te escucho. Que sucede?",
	"Quieres decirme algo?",
	"Estoy listo para lo que venga.",
	"Despues podemos entrenar un poco."
};

static const char *zeqAIGokuGreeting[] = {
	"Llegaste justo a tiempo para entrenar!",
	"Hola! Aprendiste alguna tecnica nueva?",
	"Que bueno verte por aqui otra vez!",
	"Bienvenido! Busquemos donde practicar.",
	"Hola! Quieres entrenar conmigo?",
	"Hey! Me alegra verte.",
	"Hola! Parece un buen dia para entrenar.",
	"Buenas! Espero que estes preparado."
};

static const char *zeqAIGokuChallenge[] = {
	"Veamos hasta donde podemos llegar!",
	"Empieza cuando estes listo.",
	"Probemos nuestras tecnicas en serio!",
	"Quiero aprender de tu forma de pelear.",
	"Claro! Hagamos una buena pelea.",
	"Eso suena divertido. Cuando quieras!",
	"Muestrame todo tu poder!",
	"Perfecto! No te contengas."
};

static const char *zeqAIGokuInsult[] = {
	"Prefiero que hablen nuestros golpes.",
	"No voy a enfadarme por eso.",
	"Si eres fuerte, sera un buen entrenamiento!",
	"Guardemos esa energia para el combate.",
	"Entonces demuestrame lo fuerte que eres.",
	"Hablar es facil. Peleemos!",
	"No hace falta enfadarse. Da tu mejor esfuerzo.",
	"Veamos si puedes respaldar esas palabras."
};

static const char *zeqAIGokuAcknowledgement[] = {
	"Tu tecnica me hizo pensar bastante!",
	"Aprendi algo nuevo peleando contigo.",
	"Buen esfuerzo! Sigamos mejorando.",
	"Gracias por entrenar conmigo.",
	"Gracias! Tu tambien peleas muy bien.",
	"Fue una gran pelea!",
	"Me alegra escuchar eso.",
	"Gracias! Todavia puedo mejorar mucho."
};

static const char *zeqAIGokuStatus[] = {
	"Me siento listo para otro entrenamiento.",
	"Tengo fuerzas para seguir practicando.",
	"Todo bien. Estoy atento al proximo rival.",
	"Estoy comprobando como responde mi Ki.",
	"Estoy bien y listo para continuar.",
	"Todavia me queda energia.",
	"Estoy preparado. Y tu?",
	"Nada que un poco de descanso no arregle."
};

static const char *zeqAIGokuCombat[] = {
	"No puedo distraerme en pleno combate!",
	"Este rival me obliga a concentrarme.",
	"Espera! Debo seguir sus movimientos.",
	"Luego hablamos; ahora debo defenderme.",
	"Ahora estoy ocupado con un rival!",
	"Hablamos cuando termine esta pelea!",
	"Espera un momento. Esto se puso interesante!",
	"Primero terminare este combate."
};

static const char *zeqAIGokuRecovery[] = {
	"Voy a respirar un poco antes de seguir.",
	"Necesito reunir energia, dame un momento.",
	"No quiero otra pelea sin recuperar fuerzas.",
	"Una pausa y volvemos al entrenamiento.",
	"Dame un momento para recuperar fuerzas.",
	"Estoy descansando. Enseguida estare listo.",
	"Gaste bastante energia en esa pelea.",
	"Primero recuperare mi Ki."
};

static const char *zeqAIGokuInjured[] = {
	"Sigo consciente, pero debo cuidarme.",
	"Mis piernas aun no responden bien.",
	"No seria prudente pelear asi de herido.",
	"Debo recuperarme de esos golpes.",
	"Recibi bastante dano, pero sigo en pie.",
	"No estoy al cien por ciento todavia.",
	"Esa pelea fue mas dura de lo que esperaba.",
	"Necesito recuperarme antes del siguiente combate."
};

static const char *zeqAIVegetaGeneric[] = {
	"Habla. No tengo todo el dia.",
	"Tu entrenamiento no puede esperar.",
	"El poder requiere disciplina.",
	"No busques excusas delante de mi.",
	"Habla rapido. Tengo rivales que superar.",
	"Que quieres ahora?",
	"No confundas mi paciencia con interes.",
	"Espero que esto sea importante."
};

static const char *zeqAIVegetaGreeting[] = {
	"Llegas tarde para mi gusto.",
	"Espero que hayas entrenado.",
	"Otra vez tu? Mas te vale haber mejorado.",
	"Hoy no tolerare distracciones.",
	"No me hagas perder el tiempo.",
	"Hmph. Al menos tuviste el valor de acercarte.",
	"Ya te vi. Que quieres?",
	"Un saludo no te hara mas fuerte."
};

static const char *zeqAIVegetaChallenge[] = {
	"Esta vez no habra concesiones.",
	"Intenta seguir mi ritmo.",
	"No huyas cuando empiece a atacar.",
	"Quiero comprobar si mereces ser mi rival.",
	"Prepararte no cambiara el resultado.",
	"Te mostrare el poder de un Saiyajin de elite.",
	"Acepto. Procura no decepcionarme.",
	"Ven. Terminemos con esto."
};

static const char *zeqAIVegetaInsult[] = {
	"La arrogancia sin poder es patetica.",
	"Tus amenazas no me impresionan.",
	"No confundas ruido con fuerza.",
	"Te falta entrenamiento, no palabras.",
	"Te atreves a insultar al principe de los Saiyajin?",
	"Repite eso despues de sobrevivir al combate.",
	"Tu insolencia sera castigada.",
	"Hablas demasiado para alguien tan debil."
};

static const char *zeqAIVegetaAcknowledgement[] = {
	"Ese ataque estuvo bien ejecutado.",
	"Por fin muestras algo de disciplina.",
	"Reconocer el resultado es lo minimo.",
	"No te conformes con lo que lograste.",
	"No necesito tus elogios.",
	"Por supuesto. Era el resultado esperado.",
	"Al menos reconoces la diferencia de poder.",
	"Hmph. Tu tampoco fuiste completamente inutil."
};

static const char *zeqAIVegetaStatus[] = {
	"Mi concentracion sigue intacta.",
	"No he terminado mi entrenamiento.",
	"Aun tengo fuerzas de sobra.",
	"No necesito retirarme.",
	"Estoy en perfectas condiciones.",
	"No necesito que te preocupes por mi.",
	"Todavia puedo seguir peleando.",
	"Mi poder esta lejos de agotarse."
};

static const char *zeqAIVegetaCombat[] = {
	"Este rival exige toda mi atencion.",
	"No te metas en mi pelea.",
	"Ahora estoy buscando una abertura.",
	"Deja de hablar mientras intercambio golpes.",
	"No interrumpas mi combate!",
	"Espera tu turno.",
	"Estoy ocupado humillando a este rival.",
	"Habla despues de que termine."
};

static const char *zeqAIVegetaRecovery[] = {
	"Recuperare mi Ki antes de continuar.",
	"Esta pausa es una decision tactica.",
	"No malgastare fuerzas por impaciencia.",
	"Volvere cuando mi energia este lista.",
	"Solo estoy recuperando mi poder.",
	"No es cansancio. Es preparacion.",
	"En cuanto termine, buscare otro rival.",
	"No necesito mucho tiempo para estar listo."
};

static const char *zeqAIVegetaInjured[] = {
	"Reconozco el dano, no la derrota.",
	"Debo controlar estas heridas primero.",
	"Mi orgullo no desaparece con un golpe.",
	"Aun estoy de pie, pero debo recuperarme.",
	"Estas heridas no significan nada.",
	"Un Saiyajin se vuelve mas fuerte en la adversidad.",
	"Todavia no has visto mi verdadero poder.",
	"Puedo continuar. No me subestimes."
};

static const char *zeqAIPiccoloGeneric[] = {
	"Estudia la distancia antes de atacar.",
	"Escucha con calma.",
	"No pierdas de vista tu objetivo.",
	"Una buena decision vale mas que la prisa.",
	"Estoy escuchando.",
	"Ve directo al punto.",
	"Observa antes de actuar.",
	"Que necesitas?"
};

static const char *zeqAIPiccoloGreeting[] = {
	"Llegas a tiempo. Observa el entorno.",
	"Bienvenido. Mantente concentrado.",
	"Espero que estes descansado.",
	"Prepararemos el entrenamiento con calma.",
	"Saludos. Mantente alerta.",
	"Hola. No bajes la guardia.",
	"Te estaba esperando.",
	"Bien. Ya estas aqui."
};

static const char *zeqAIPiccoloChallenge[] = {
	"Pon a prueba tu control del Ki.",
	"Buscare los fallos de tu defensa.",
	"Quiero ver como ajustas tu estrategia.",
	"No dependas de un solo ataque.",
	"Ataca cuando estes preparado.",
	"Acepto. Quiero ver tu estrategia.",
	"No esperes que me contenga.",
	"Comienza cuando quieras."
};

static const char *zeqAIPiccoloInsult[] = {
	"Perder la calma te hara predecible.",
	"No necesito responder a tus amenazas.",
	"Tus insultos no cambiaran mi estrategia.",
	"Gasta menos aire y observa mas.",
	"Las provocaciones no ganan combates.",
	"Concentrate. Tus palabras revelan inseguridad.",
	"No desperdiciare energia respondiendo a eso.",
	"Demuestra tu valor con acciones."
};

static const char *zeqAIPiccoloAcknowledgement[] = {
	"Tu defensa fue mas consistente.",
	"Esa decision fue acertada.",
	"Has controlado mejor tu energia.",
	"Recuerda lo que aprendiste hoy.",
	"Buen trabajo. Sigue mejorando.",
	"Has aprendido algo de esta pelea.",
	"Gracias. Aun quedan errores que corregir.",
	"Tu desempeno tambien fue aceptable."
};

static const char *zeqAIPiccoloStatus[] = {
	"Mantengo el control de mi energia.",
	"Estoy evaluando mis opciones.",
	"Mi concentracion es estable.",
	"Puedo entrenar sin comprometer mi defensa.",
	"Estoy en condiciones de continuar.",
	"Mi energia es suficiente.",
	"Necesito evaluar la situacion.",
	"Estoy bien. Presta atencion al entorno."
};

static const char *zeqAIPiccoloCombat[] = {
	"Necesito observar su siguiente movimiento.",
	"No puedo atenderte mientras defiendo.",
	"Estoy midiendo su ritmo de ataque.",
	"Esta pelea requiere paciencia.",
	"Estoy analizando a mi oponente.",
	"No me distraigas durante el combate.",
	"Hablaremos cuando esto termine.",
	"Ahora debo concentrarme."
};

static const char *zeqAIPiccoloRecovery[] = {
	"Voy a estabilizar mi respiracion.",
	"Recuperar Ki tambien exige concentracion.",
	"Esperare antes de gastar mas energia.",
	"Una pausa ahora es preferible a un error.",
	"Estoy recuperando energia. Vigila el area.",
	"Necesito un momento antes del siguiente combate.",
	"Descansar ahora evitara errores despues.",
	"Mantendre la guardia mientras me recupero."
};

static const char *zeqAIPiccoloInjured[] = {
	"No ignorare estas heridas.",
	"Debo evitar esfuerzos innecesarios.",
	"Mi defensa debe compensar el dano.",
	"Primero recuperare estabilidad.",
	"Estoy herido, pero la situacion esta controlada.",
	"Necesito recuperar parte de mi energia.",
	"El dano es considerable. Debo ser prudente.",
	"Continuare cuando vuelva a estar preparado."
};

static const char *zeqAIFreezerGeneric[] = {
	"Haz que esta conversacion valga la pena.",
	"La paciencia no es uno de mis regalos.",
	"Me intriga tu atrevimiento.",
	"Puedes hablar mientras siga interesado.",
	"Puedes continuar. Me estas entreteniendo.",
	"Que curioso. Sigue hablando.",
	"Espero que esto valga mi tiempo.",
	"Tienes toda mi atencion... por ahora."
};

static const char *zeqAIFreezerGreeting[] = {
	"Has elegido un momento curioso para venir.",
	"Espero una presentacion digna.",
	"Otro visitante? Esto promete.",
	"Procura mantener esos modales.",
	"Que inesperadamente educado de tu parte.",
	"Un saludo? Que adorable.",
	"Hola. Intenta no aburrirme.",
	"Veo que conoces los modales."
};

static const char *zeqAIFreezerChallenge[] = {
	"No te concedere una segunda oportunidad.",
	"Quiero ver cuanto dura tu entusiasmo.",
	"Acercate si aun tienes valor.",
	"Intentare no terminar demasiado pronto.",
	"Sera un combate muy breve.",
	"Acepto. Me vendra bien algo de diversion.",
	"Que valentia tan poco conveniente.",
	"Adelante. Intenta impresionarme."
};

static const char *zeqAIFreezerInsult[] = {
	"Esa lengua te mete en problemas.",
	"Que pobre intento de intimidacion.",
	"Tu desprecio es bastante inoportuno.",
	"La provocacion tendra su precio.",
	"Pronto lamentaras esas palabras.",
	"Tu insolencia resulta casi divertida.",
	"Disfruta tus ultimos momentos de confianza.",
	"Acabas de convertirte en mi prioridad."
};

static const char *zeqAIFreezerAcknowledgement[] = {
	"Veo que sabes apreciar una demostracion.",
	"Tu observacion es sorprendentemente correcta.",
	"Que agradable escuchar algo sensato.",
	"Conserva esa lucidez.",
	"Al fin alguien con buen criterio.",
	"Naturalmente. La superioridad es evidente.",
	"Tu reconocimiento llega un poco tarde.",
	"Me alegra que comprendas tu posicion."
};

static const char *zeqAIFreezerStatus[] = {
	"Mi compostura sigue impecable.",
	"Aun no tengo motivos para retirarme.",
	"La jornada todavia puede entretenerme.",
	"Mi energia sigue bajo control.",
	"Estoy perfectamente bien.",
	"Esto no ha requerido ni una fraccion de mi poder.",
	"Mi estado no deberia preocuparte.",
	"Todavia puedo divertirme un poco mas."
};

static const char *zeqAIFreezerCombat[] = {
	"No arruines el momento con preguntas.",
	"Estoy atendiendo a un oponente insistente.",
	"Esta interrupcion resulta irritante.",
	"Mi atencion pertenece a este combate.",
	"Estoy ocupado. Espera tu turno para sufrir.",
	"No interrumpas mi entretenimiento.",
	"Enseguida terminare con este oponente.",
	"Observa con atencion. Podrias aprender algo."
};

static const char *zeqAIFreezerRecovery[] = {
	"Reunire energia antes de seguir.",
	"Una pausa no altera mi posicion.",
	"Prefiero elegir cuando continuar.",
	"Deja que recupere mi Ki en paz.",
	"Solo estoy recuperando una cantidad insignificante de energia.",
	"No confundas esta pausa con debilidad.",
	"En breve continuara la demostracion.",
	"Descansare mientras nadie digno aparezca."
};

static const char *zeqAIFreezerInjured[] = {
	"Admito que ese golpe fue desagradable.",
	"Estas heridas requieren una pausa.",
	"No disfrutare esta molestia mucho tiempo.",
	"Debo recuperarme antes de ajustar cuentas.",
	"Esto es apenas un rasguno.",
	"Alguien tuvo una suerte extraordinaria.",
	"Mi paciencia esta mas herida que mi cuerpo.",
	"El proximo combate sera mucho menos indulgente."
};

static const char *zeqAIDefaultGeneric[] = {
	"Podemos comentar el entrenamiento.",
	"Que parte quieres practicar?",
	"Cada combate aporta experiencia.",
	"Estoy siguiendo la conversacion.",
	"Te escucho.",
	"Que necesitas?",
	"Estoy atento.",
	"Puedes continuar."
};

static const char *zeqAIDefaultGreeting[] = {
	"Bienvenido a la arena.",
	"Que bueno encontrarte aqui.",
	"Listo para otra sesion?",
	"Hola. Espero un buen entrenamiento.",
	"Hola. Preparado para combatir?",
	"Buenas. Nos veremos en la arena.",
	"Hola. Mantente preparado.",
	"Saludos."
};

static const char *zeqAIDefaultChallenge[] = {
	"Probemos nuestras defensas.",
	"Empezamos cuando estes preparado.",
	"Sera una buena prueba para ambos.",
	"Demos lo mejor en esta pelea.",
	"Acepto el desafio.",
	"Cuando quieras.",
	"Veamos quien gana.",
	"Estoy listo para combatir."
};

static const char *zeqAIDefaultInsult[] = {
	"No necesito discutir para pelear.",
	"No me desconcentrare por una burla.",
	"Las amenazas no sustituyen la practica.",
	"Resolvamos la diferencia en la arena.",
	"Demuestralo en combate.",
	"Las palabras no deciden al ganador.",
	"No pienso retroceder.",
	"Veremos si tienes razon."
};

static const char *zeqAIDefaultAcknowledgement[] = {
	"Tuviste buen control del combate.",
	"Aprendi de ese intercambio.",
	"Gracias por compartir el entrenamiento.",
	"Reconozco tu esfuerzo.",
	"Gracias.",
	"Fue un buen combate.",
	"Tu tambien lo hiciste bien.",
	"Seguire mejorando."
};

static const char *zeqAIDefaultStatus[] = {
	"Estoy atento y preparado.",
	"Mi energia me permite continuar.",
	"Estoy revisando mis opciones.",
	"Me siento estable por ahora.",
	"Estoy listo.",
	"Me encuentro bien.",
	"Todavia tengo energia.",
	"Puedo continuar."
};

static const char *zeqAIDefaultCombat[] = {
	"Debo atender a mi rival.",
	"Ahora necesito mantener la guardia.",
	"Estoy buscando una oportunidad de ataque.",
	"No puedo conversar en este intercambio.",
	"Estoy combatiendo ahora.",
	"Hablamos cuando termine.",
	"Necesito concentrarme.",
	"Espera un momento."
};

static const char *zeqAIDefaultRecovery[] = {
	"Recuperare el Ki antes de continuar.",
	"Voy a tomar una pausa breve.",
	"Necesito estabilizar mi energia.",
	"Avisare cuando pueda volver a entrenar.",
	"Estoy recuperando fuerzas.",
	"Necesito descansar un momento.",
	"Volvere al combate en cuanto este listo.",
	"Estoy recargando mi energia."
};

static const char *zeqAIDefaultInjured[] = {
	"Debo cuidar las heridas antes de seguir.",
	"Recibi golpes que no puedo ignorar.",
	"Mi cuerpo necesita recuperarse.",
	"Estoy de pie, pero necesito una pausa.",
	"He recibido bastante dano.",
	"Necesito recuperarme.",
	"No estoy al maximo todavia.",
	"Puedo continuar, pero debo tener cuidado."
};

/*
 * Bancos en ingles. Cada personalidad conserva el mismo tono,
 * pero no se realiza una traduccion literal durante la partida:
 * las frases ya estan preparadas y no requieren red ni API.
 */
static const char *zeqAIEnglishGokuGeneric[] = {
	"What technique would you like to practice?",
	"Every opponent teaches me something new.",
	"We can learn from each other.",
	"We can train without competing too.",
	"I'm listening. What's up?",
	"Did you want to tell me something?",
	"We can train together later."
};

static const char *zeqAIEnglishGokuGreeting[] = {
	"Just in time to train!",
	"Hi! Learned any new techniques?",
	"Good to see you again!",
	"Welcome! Let's find somewhere to practice.",
	"Hey! Do you want to train with me?",
	"Hello! It's good to see you.",
	"Hi! I hope you're ready."
};

static const char *zeqAIEnglishGokuChallenge[] = {
	"Let's see how far we can push ourselves!",
	"Start when you're ready.",
	"Let's test our techniques!",
	"I want to learn from your fighting style.",
	"Sure! Let's have a great fight.",
	"Sounds fun! Give me everything you've got.",
	"All right! Don't hold back."
};

static const char *zeqAIEnglishGokuInsult[] = {
	"Let our fighting do the talking.",
	"I won't get angry over that.",
	"If you're strong, this will be great training!",
	"Save that energy for the fight.",
	"Then show me how strong you are.",
	"Talking is easy. Let's fight!",
	"Let's see if you can back that up."
};

static const char *zeqAIEnglishGokuAcknowledgement[] = {
	"Your technique made me think!",
	"I learned something fighting you.",
	"Great effort! Let's keep improving.",
	"Thanks for training with me.",
	"Thanks! You fought really well too.",
	"That was a great fight!",
	"Thanks! I can still get much stronger."
};

static const char *zeqAIEnglishGokuStatus[] = {
	"Ready for another training session.",
	"I can keep practicing.",
	"All good. Watching for the next opponent.",
	"I'm checking how my Ki responds.",
	"I'm fine and ready to keep going.",
	"I've still got plenty of energy.",
	"I'm ready. How about you?"
};

static const char *zeqAIEnglishGokuCombat[] = {
	"I can't get distracted during a fight!",
	"This opponent makes me concentrate.",
	"Wait! I need to track their movements.",
	"We'll talk later; I must defend myself.",
	"I'm busy with an opponent right now!",
	"We can talk after this fight!",
	"Hold on. This is getting interesting!"
};

static const char *zeqAIEnglishGokuRecovery[] = {
	"I'll catch my breath first.",
	"I need to gather energy; give me a moment.",
	"No more fights until I recover.",
	"A short break, then back to training.",
	"Give me a moment to recover.",
	"I'm resting. I'll be ready soon.",
	"I used a lot of energy in that fight."
};

static const char *zeqAIEnglishGokuInjured[] = {
	"Still conscious, but I must be careful.",
	"My legs aren't responding well yet.",
	"Fighting this injured wouldn't be wise.",
	"I need to recover from those hits.",
	"I took a lot of damage, but I'm still standing.",
	"I'm not at full strength yet.",
	"That fight was tougher than I expected."
};

static const char *zeqAIEnglishVegetaGeneric[] = {
	"Speak. I haven't got all day.",
	"Your training cannot wait.",
	"Power demands discipline.",
	"Don't make excuses in front of me.",
	"Speak quickly. I have rivals to surpass.",
	"What do you want now?",
	"I hope this is important."
};

static const char *zeqAIEnglishVegetaGreeting[] = {
	"You're late for my liking.",
	"I hope you've been training.",
	"You again? You'd better have improved.",
	"I won't tolerate distractions today.",
	"Don't waste my time.",
	"Hmph. At least you had the courage to approach me.",
	"I've seen you. What do you want?"
};

static const char *zeqAIEnglishVegetaChallenge[] = {
	"No concessions this time.",
	"Try to keep up with me.",
	"Don't run once I start attacking.",
	"Let's see if you deserve to be my rival.",
	"Preparing yourself won't change the outcome.",
	"I'll show you the power of an elite Saiyan.",
	"I accept. Try not to disappoint me."
};

static const char *zeqAIEnglishVegetaInsult[] = {
	"Arrogance without power is pathetic.",
	"Your threats don't impress me.",
	"Don't mistake noise for strength.",
	"You need training, not more words.",
	"You dare insult the prince of all Saiyans?",
	"Say that again after you survive the fight.",
	"Your insolence will be punished."
};

static const char *zeqAIEnglishVegetaAcknowledgement[] = {
	"That attack was well executed.",
	"You're finally showing some discipline.",
	"Acknowledging the result is the least you can do.",
	"Don't settle for what you've achieved.",
	"I don't need your praise.",
	"Of course. That outcome was expected.",
	"At least you recognize the difference in power."
};

static const char *zeqAIEnglishVegetaStatus[] = {
	"My focus remains intact.",
	"My training isn't over.",
	"I've still got strength to spare.",
	"I don't need to withdraw.",
	"I'm in perfect condition.",
	"I don't need you to worry about me.",
	"I can still keep fighting."
};

static const char *zeqAIEnglishVegetaCombat[] = {
	"This opponent demands my full attention.",
	"Stay out of my fight.",
	"I'm looking for an opening right now.",
	"Stop talking while I'm trading blows.",
	"Do not interrupt my fight!",
	"Wait for your turn.",
	"I'm busy humiliating this opponent."
};

static const char *zeqAIEnglishVegetaRecovery[] = {
	"I'll restore my Ki before continuing.",
	"This pause is a tactical decision.",
	"I won't waste strength through impatience.",
	"I'll return when my energy is ready.",
	"I'm only restoring my power.",
	"Don't mistake this pause for weakness.",
	"I'll find another opponent as soon as I'm ready."
};

static const char *zeqAIEnglishVegetaInjured[] = {
	"I acknowledge the damage, not defeat.",
	"I must deal with these wounds first.",
	"One hit won't erase my pride.",
	"I'm still standing, but I need to recover.",
	"These wounds mean nothing.",
	"A Saiyan grows stronger through adversity.",
	"You still haven't seen my true power."
};

static const char *zeqAIEnglishPiccoloGeneric[] = {
	"Study the distance before attacking.",
	"Listen calmly.",
	"Don't lose sight of your objective.",
	"A good decision matters more than haste.",
	"I'm listening.",
	"Get to the point.",
	"What do you need?"
};

static const char *zeqAIEnglishPiccoloGreeting[] = {
	"You're on time. Watch your surroundings.",
	"Welcome. Stay focused.",
	"I hope you're rested.",
	"We'll prepare our training calmly.",
	"Greetings. Stay alert.",
	"Hello. Don't lower your guard.",
	"I was expecting you."
};

static const char *zeqAIEnglishPiccoloChallenge[] = {
	"Put your Ki control to the test.",
	"I'll look for flaws in your defense.",
	"Show me how you adapt your strategy.",
	"Don't rely on a single attack.",
	"Attack when you're ready.",
	"I accept. I want to see your strategy.",
	"Don't expect me to hold back."
};

static const char *zeqAIEnglishPiccoloInsult[] = {
	"Losing your temper makes you predictable.",
	"I don't need to answer your threats.",
	"Your insults won't change my strategy.",
	"Talk less and observe more.",
	"Provocations don't win battles.",
	"Focus. Your words reveal insecurity.",
	"Prove your worth through action."
};

static const char *zeqAIEnglishPiccoloAcknowledgement[] = {
	"Your defense was more consistent.",
	"That was a sound decision.",
	"You controlled your energy better.",
	"Remember what you learned today.",
	"Good work. Keep improving.",
	"You learned something from this fight.",
	"Thanks. There are still mistakes to correct."
};

static const char *zeqAIEnglishPiccoloStatus[] = {
	"I'm keeping my energy under control.",
	"I'm evaluating my options.",
	"My focus is steady.",
	"I can train without compromising my defense.",
	"I'm able to continue.",
	"My energy is sufficient.",
	"I'm fine. Pay attention to your surroundings."
};

static const char *zeqAIEnglishPiccoloCombat[] = {
	"I need to watch their next move.",
	"I can't talk while defending.",
	"I'm measuring their attack rhythm.",
	"This fight requires patience.",
	"I'm analyzing my opponent.",
	"Don't distract me during combat.",
	"We can talk when this is over."
};

static const char *zeqAIEnglishPiccoloRecovery[] = {
	"I'll steady my breathing.",
	"Recovering Ki also requires focus.",
	"I'll wait before spending more energy.",
	"A pause now is better than a mistake.",
	"I'm restoring my energy. Watch the area.",
	"I need a moment before the next fight.",
	"Resting now will prevent mistakes later."
};

static const char *zeqAIEnglishPiccoloInjured[] = {
	"I won't ignore these wounds.",
	"I must avoid unnecessary exertion.",
	"My defense must compensate for the damage.",
	"I'll regain stability first.",
	"I'm injured, but the situation is under control.",
	"I need to recover some energy.",
	"The damage is considerable. I must be cautious."
};

static const char *zeqAIEnglishFreezerGeneric[] = {
	"Make this conversation worthwhile.",
	"Patience is not one of my gifts.",
	"Your boldness intrigues me.",
	"You may speak while I'm still interested.",
	"You may continue. You're entertaining me.",
	"How curious. Keep talking.",
	"You have my attention... for now."
};

static const char *zeqAIEnglishFreezerGreeting[] = {
	"An unusual moment for your arrival.",
	"I expect a worthy introduction.",
	"Another visitor? How promising.",
	"Do maintain those manners.",
	"How unexpectedly polite of you.",
	"A greeting? How adorable.",
	"Hello. Try not to bore me."
};

static const char *zeqAIEnglishFreezerChallenge[] = {
	"I won't grant a second chance.",
	"Let's see how long your enthusiasm lasts.",
	"Come closer if you're still brave.",
	"I'll try not to finish too soon.",
	"It will be a very brief fight.",
	"I accept. A little entertainment will be welcome.",
	"Go ahead. Try to impress me."
};

static const char *zeqAIEnglishFreezerInsult[] = {
	"That tongue gets you into trouble.",
	"What a poor attempt at intimidation.",
	"Your contempt is rather ill-timed.",
	"That provocation will have its price.",
	"You will regret those words very soon.",
	"Your insolence is almost amusing.",
	"You've just made yourself my priority."
};

static const char *zeqAIEnglishFreezerAcknowledgement[] = {
	"You can appreciate a demonstration, I see.",
	"Your observation is surprisingly correct.",
	"How pleasant to hear something sensible.",
	"Hold on to that clarity.",
	"At last, someone with good judgment.",
	"Naturally. My superiority is obvious.",
	"I'm glad you understand your position."
};

static const char *zeqAIEnglishFreezerStatus[] = {
	"My composure remains impeccable.",
	"I have no reason to withdraw yet.",
	"This day may still amuse me.",
	"My energy remains under control.",
	"I'm perfectly fine.",
	"This hasn't required a fraction of my power.",
	"My condition should not concern you."
};

static const char *zeqAIEnglishFreezerCombat[] = {
	"Don't spoil the moment with questions.",
	"I'm dealing with a persistent opponent.",
	"This interruption is irritating.",
	"My attention belongs to this fight.",
	"I'm busy. Wait for your turn to suffer.",
	"Do not interrupt my entertainment.",
	"I'll finish this opponent shortly."
};

static const char *zeqAIEnglishFreezerRecovery[] = {
	"I'll gather energy before continuing.",
	"A pause doesn't change my position.",
	"I prefer to choose when to continue.",
	"Let me restore my Ki in peace.",
	"I'm merely restoring an insignificant amount of energy.",
	"Do not mistake this pause for weakness.",
	"The demonstration will continue shortly."
};

static const char *zeqAIEnglishFreezerInjured[] = {
	"I admit that hit was unpleasant.",
	"These wounds require a pause.",
	"I won't endure this nuisance for long.",
	"I must recover before settling accounts.",
	"This is barely a scratch.",
	"Someone was extraordinarily lucky.",
	"My patience is more wounded than my body."
};

static const char *zeqAIEnglishDefaultGeneric[] = {
	"We can discuss our training.",
	"What would you like to practice?",
	"Every fight brings experience.",
	"I'm following the conversation.",
	"I'm listening.",
	"What do you need?",
	"You may continue."
};

static const char *zeqAIEnglishDefaultGreeting[] = {
	"Welcome to the arena.",
	"Good to see you here.",
	"Ready for another session?",
	"Hi. Looking forward to good training.",
	"Hello. Are you ready to fight?",
	"Greetings. We'll meet in the arena.",
	"Hi. Stay prepared."
};

static const char *zeqAIEnglishDefaultChallenge[] = {
	"Let's test our defenses.",
	"We start when you're ready.",
	"This will be a good test for both of us.",
	"Let's give this fight our best.",
	"I accept the challenge.",
	"Whenever you're ready.",
	"Let's see who wins."
};

static const char *zeqAIEnglishDefaultInsult[] = {
	"I don't need an argument to fight.",
	"A taunt won't break my focus.",
	"Threats don't replace practice.",
	"Let's settle our differences in the arena.",
	"Prove it in combat.",
	"Words don't decide the winner.",
	"We'll see if you're right."
};

static const char *zeqAIEnglishDefaultAcknowledgement[] = {
	"You controlled the fight well.",
	"I learned from that exchange.",
	"Thanks for sharing the training.",
	"I recognize your effort.",
	"Thank you.",
	"That was a good fight.",
	"You did well too."
};

static const char *zeqAIEnglishDefaultStatus[] = {
	"I'm alert and prepared.",
	"My energy allows me to continue.",
	"I'm reviewing my options.",
	"I feel steady for now.",
	"I'm ready.",
	"I'm doing well.",
	"I can continue."
};

static const char *zeqAIEnglishDefaultCombat[] = {
	"I must focus on my opponent.",
	"I need to keep my guard up now.",
	"I'm looking for an attacking opportunity.",
	"I can't talk during this exchange.",
	"I'm fighting right now.",
	"We'll talk when this is over.",
	"I need to focus."
};

static const char *zeqAIEnglishDefaultRecovery[] = {
	"I'll restore my Ki before continuing.",
	"I'll take a short break.",
	"I need to steady my energy.",
	"I'll let you know when I can train again.",
	"I'm recovering my strength.",
	"I need to rest for a moment.",
	"I'll return to battle when I'm ready."
};

static const char *zeqAIEnglishDefaultInjured[] = {
	"I must tend to my wounds first.",
	"I took hits I can't ignore.",
	"My body needs to recover.",
	"I'm standing, but I need a break.",
	"I've taken considerable damage.",
	"I need to recover.",
	"I'm not at full strength yet."
};

/*
 * Frases autonomas: se activan por cambios reales del estado
 * del combate y no requieren un mensaje del jugador.
 */
static const char *zeqAIGokuEventTransformed[] = {
	"Ahora luchare con un poco mas de poder!",
	"Bien! Veamos hasta donde llega esta forma!"
};

static const char *zeqAIGokuEventRivalTransformed[] = {
	"Increible! Asi que aun tenias mas poder!",
	"Eso es! Muestrame todo lo que tienes!"
};

static const char *zeqAIGokuEventVictory[] = {
	"Fue una gran pelea!",
	"Gracias por el combate. Me diverti mucho!"
};

static const char *zeqAIGokuEventRecovery[] = {
	"Recuperare fuerzas antes de continuar.",
	"Dame un momento. La siguiente pelea sera aun mejor!"
};

static const char *zeqAIVegetaEventTransformed[] = {
	"Contempla el poder de un verdadero Saiyajin!",
	"Ya es hora de terminar con esto."
};

static const char *zeqAIVegetaEventRivalTransformed[] = {
	"Hmph. Al fin decides mostrar tu verdadero poder.",
	"Una transformacion no sera suficiente para superarme."
};

static const char *zeqAIVegetaEventVictory[] = {
	"El resultado nunca estuvo en duda.",
	"Otro rival incapaz de alcanzar mi nivel."
};

static const char *zeqAIVegetaEventRecovery[] = {
	"Recuperare mi energia y continuare.",
	"Esta pausa no durara mucho."
};

static const char *zeqAIPiccoloEventTransformed[] = {
	"Aumentare mi poder para terminar el combate.",
	"Es momento de luchar en serio."
};

static const char *zeqAIPiccoloEventRivalTransformed[] = {
	"Su energia ha cambiado. Debo adaptar mi estrategia.",
	"Una nueva forma... tendre que mantenerme alerta."
};

static const char *zeqAIPiccoloEventVictory[] = {
	"El combate ha terminado.",
	"Buena pelea. Aun tienes mucho que aprender."
};

static const char *zeqAIPiccoloEventRecovery[] = {
	"Recuperare energia antes de buscar otro rival.",
	"Necesito prepararme para el siguiente combate."
};

static const char *zeqAIFreezerEventTransformed[] = {
	"Considerate afortunado de contemplar esta forma.",
	"Ahora comprenderas la diferencia entre nosotros."
};

static const char *zeqAIFreezerEventRivalTransformed[] = {
	"Que adorable. Crees que esa forma te salvara?",
	"Interesante... pero sigues estando por debajo de mi."
};

static const char *zeqAIFreezerEventVictory[] = {
	"Que resultado tan predecible.",
	"Esperaba que duraras un poco mas."
};

static const char *zeqAIFreezerEventRecovery[] = {
	"Restaurare mi energia mientras aparece alguien digno.",
	"Una pausa insignificante antes de continuar."
};

static const char *zeqAIDefaultEventTransformed[] = {
	"Ahora usare todo mi poder!",
	"Es hora de subir de nivel!"
};

static const char *zeqAIDefaultEventRivalTransformed[] = {
	"El rival se ha transformado!",
	"Su poder aumento. Debo estar preparado."
};

static const char *zeqAIDefaultEventVictory[] = {
	"El combate termino.",
	"Fue una buena pelea."
};

static const char *zeqAIDefaultEventRecovery[] = {
	"Recuperare fuerzas antes de continuar.",
	"Necesito prepararme para el siguiente combate."
};

static const char *zeqAIEnglishGokuEventTransformed[] = {
	"Now I'll fight with a little more power!",
	"All right! Let's see how far this form can go!"
};

static const char *zeqAIEnglishGokuEventRivalTransformed[] = {
	"Amazing! So you still had more power!",
	"That's it! Show me everything you've got!"
};

static const char *zeqAIEnglishGokuEventVictory[] = {
	"That was a great fight!",
	"Thanks for the battle. I had a lot of fun!"
};

static const char *zeqAIEnglishGokuEventRecovery[] = {
	"I'll recover my strength before continuing.",
	"Give me a moment. The next fight will be even better!"
};

static const char *zeqAIEnglishVegetaEventTransformed[] = {
	"Witness the power of a true Saiyan!",
	"It's time to put an end to this."
};

static const char *zeqAIEnglishVegetaEventRivalTransformed[] = {
	"Hmph. You finally decided to show your true power.",
	"A transformation won't be enough to surpass me."
};

static const char *zeqAIEnglishVegetaEventVictory[] = {
	"The outcome was never in doubt.",
	"Another opponent who couldn't reach my level."
};

static const char *zeqAIEnglishVegetaEventRecovery[] = {
	"I'll restore my energy and continue.",
	"This pause won't last long."
};

static const char *zeqAIEnglishPiccoloEventTransformed[] = {
	"I'll raise my power and finish this fight.",
	"It's time to fight seriously."
};

static const char *zeqAIEnglishPiccoloEventRivalTransformed[] = {
	"His energy changed. I must adapt my strategy.",
	"A new form... I'll have to stay alert."
};

static const char *zeqAIEnglishPiccoloEventVictory[] = {
	"The fight is over.",
	"Good fight. You still have much to learn."
};

static const char *zeqAIEnglishPiccoloEventRecovery[] = {
	"I'll restore my energy before finding another opponent.",
	"I need to prepare for the next battle."
};

static const char *zeqAIEnglishFreezerEventTransformed[] = {
	"Consider yourself fortunate to witness this form.",
	"Now you'll understand the difference between us."
};

static const char *zeqAIEnglishFreezerEventRivalTransformed[] = {
	"How adorable. Do you think that form will save you?",
	"Interesting... but you're still beneath me."
};

static const char *zeqAIEnglishFreezerEventVictory[] = {
	"What a predictable outcome.",
	"I expected you to last a little longer."
};

static const char *zeqAIEnglishFreezerEventRecovery[] = {
	"I'll restore my energy while someone worthy appears.",
	"An insignificant pause before I continue."
};

static const char *zeqAIEnglishDefaultEventTransformed[] = {
	"Now I'll use all my power!",
	"It's time to reach the next level!"
};

static const char *zeqAIEnglishDefaultEventRivalTransformed[] = {
	"The opponent transformed!",
	"His power increased. I must be ready."
};

static const char *zeqAIEnglishDefaultEventVictory[] = {
	"The fight is over.",
	"That was a good fight."
};

static const char *zeqAIEnglishDefaultEventRecovery[] = {
	"I'll recover my strength before continuing.",
	"I need to prepare for the next fight."
};

#define ZEQ_AI_DIALOGUE_BANK( prefix ) \
	{ \
		prefix##Generic, \
		ZEQ_AI_DIALOGUE_ARRAY_COUNT( prefix##Generic ), \
		prefix##Greeting, \
		ZEQ_AI_DIALOGUE_ARRAY_COUNT( prefix##Greeting ), \
		prefix##Challenge, \
		ZEQ_AI_DIALOGUE_ARRAY_COUNT( prefix##Challenge ), \
		prefix##Insult, \
		ZEQ_AI_DIALOGUE_ARRAY_COUNT( prefix##Insult ), \
		prefix##Acknowledgement, \
		ZEQ_AI_DIALOGUE_ARRAY_COUNT( prefix##Acknowledgement ), \
		prefix##Status, \
		ZEQ_AI_DIALOGUE_ARRAY_COUNT( prefix##Status ), \
		prefix##Combat, \
		ZEQ_AI_DIALOGUE_ARRAY_COUNT( prefix##Combat ), \
		prefix##Recovery, \
		ZEQ_AI_DIALOGUE_ARRAY_COUNT( prefix##Recovery ), \
		prefix##Injured, \
		ZEQ_AI_DIALOGUE_ARRAY_COUNT( prefix##Injured ) \
	}

static zeqAIDialogueBank_t zeqAIGokuBank =
	ZEQ_AI_DIALOGUE_BANK( zeqAIGoku );

static zeqAIDialogueBank_t zeqAIVegetaBank =
	ZEQ_AI_DIALOGUE_BANK( zeqAIVegeta );

static zeqAIDialogueBank_t zeqAIPiccoloBank =
	ZEQ_AI_DIALOGUE_BANK( zeqAIPiccolo );

static zeqAIDialogueBank_t zeqAIFreezerBank =
	ZEQ_AI_DIALOGUE_BANK( zeqAIFreezer );

static zeqAIDialogueBank_t zeqAIDefaultBank =
	ZEQ_AI_DIALOGUE_BANK( zeqAIDefault );

static zeqAIDialogueBank_t zeqAIEnglishGokuBank =
	ZEQ_AI_DIALOGUE_BANK( zeqAIEnglishGoku );

static zeqAIDialogueBank_t zeqAIEnglishVegetaBank =
	ZEQ_AI_DIALOGUE_BANK( zeqAIEnglishVegeta );

static zeqAIDialogueBank_t zeqAIEnglishPiccoloBank =
	ZEQ_AI_DIALOGUE_BANK( zeqAIEnglishPiccolo );

static zeqAIDialogueBank_t zeqAIEnglishFreezerBank =
	ZEQ_AI_DIALOGUE_BANK( zeqAIEnglishFreezer );

static zeqAIDialogueBank_t zeqAIEnglishDefaultBank =
	ZEQ_AI_DIALOGUE_BANK( zeqAIEnglishDefault );

#define ZEQ_AI_DIALOGUE_EVENT_BANK( prefix ) \
	{ \
		prefix##EventTransformed, \
		ZEQ_AI_DIALOGUE_ARRAY_COUNT( \
			prefix##EventTransformed \
		), \
		prefix##EventRivalTransformed, \
		ZEQ_AI_DIALOGUE_ARRAY_COUNT( \
			prefix##EventRivalTransformed \
		), \
		prefix##EventVictory, \
		ZEQ_AI_DIALOGUE_ARRAY_COUNT( \
			prefix##EventVictory \
		), \
		prefix##EventRecovery, \
		ZEQ_AI_DIALOGUE_ARRAY_COUNT( \
			prefix##EventRecovery \
		) \
	}

static zeqAIDialogueEventBank_t zeqAIGokuEventBank =
	ZEQ_AI_DIALOGUE_EVENT_BANK( zeqAIGoku );

static zeqAIDialogueEventBank_t zeqAIVegetaEventBank =
	ZEQ_AI_DIALOGUE_EVENT_BANK( zeqAIVegeta );

static zeqAIDialogueEventBank_t zeqAIPiccoloEventBank =
	ZEQ_AI_DIALOGUE_EVENT_BANK( zeqAIPiccolo );

static zeqAIDialogueEventBank_t zeqAIFreezerEventBank =
	ZEQ_AI_DIALOGUE_EVENT_BANK( zeqAIFreezer );

static zeqAIDialogueEventBank_t zeqAIDefaultEventBank =
	ZEQ_AI_DIALOGUE_EVENT_BANK( zeqAIDefault );

static zeqAIDialogueEventBank_t
	zeqAIEnglishGokuEventBank =
		ZEQ_AI_DIALOGUE_EVENT_BANK(
			zeqAIEnglishGoku
		);

static zeqAIDialogueEventBank_t
	zeqAIEnglishVegetaEventBank =
		ZEQ_AI_DIALOGUE_EVENT_BANK(
			zeqAIEnglishVegeta
		);

static zeqAIDialogueEventBank_t
	zeqAIEnglishPiccoloEventBank =
		ZEQ_AI_DIALOGUE_EVENT_BANK(
			zeqAIEnglishPiccolo
		);

static zeqAIDialogueEventBank_t
	zeqAIEnglishFreezerEventBank =
		ZEQ_AI_DIALOGUE_EVENT_BANK(
			zeqAIEnglishFreezer
		);

static zeqAIDialogueEventBank_t
	zeqAIEnglishDefaultEventBank =
		ZEQ_AI_DIALOGUE_EVENT_BANK(
			zeqAIEnglishDefault
		);

/* Native PT presentation banks and reactions; preference is resolved per human. */
#include "zeq_ai_dialogue_pt_banks.h"
#include "zeq_ai_dialogue_pt_reactions.h"

static char
	zeqAIDialoguePendingText[MAX_CLIENTS][MAX_SAY_TEXT];

static char
	zeqAIDialogueLastText[MAX_CLIENTS][MAX_SAY_TEXT];

static int
	zeqAIDialogueSpeakTime[MAX_CLIENTS];

static int
	zeqAIDialogueCooldownUntil[MAX_CLIENTS];

/*
 * Evita que un bot herido llene el chat y renueve la orden HELP
 * continuamente mientras sigue bajo ataque.
 */
static int
	zeqAIDialogueHelpCooldownUntil[MAX_CLIENTS];

/*
 * Un unico reloj global mantiene legible el chat de descanso. Evita que
 * todos los bots hablen en el mismo frame y protege el canal fiable.
 */
static int zeqAIDialogueNextBreakChatTime;

static zeqAIDialogueLanguage_t
	zeqAIDialoguePreferredLanguage[MAX_CLIENTS];

static qboolean
	zeqAIDialogueLanguageInitialized[MAX_CLIENTS];

static qboolean
	zeqAIDialogueEventInitialized[MAX_CLIENTS];

static int
	zeqAIDialogueLastOwnTier[MAX_CLIENTS];

static int
	zeqAIDialogueLastTargetClient[MAX_CLIENTS];

static int
	zeqAIDialogueLastTargetTier[MAX_CLIENTS];

static qboolean
	zeqAIDialogueLastTargetAlive[MAX_CLIENTS];

static qboolean
	zeqAIDialogueWasRecovering[MAX_CLIENTS];

static qboolean
	zeqAIDialogueWasStruggling[MAX_CLIENTS];

static qboolean
	zeqAIDialogueWasCritical[MAX_CLIENTS];

/* Estado visible de los demas combatientes para reacciones de terceros. */
static qboolean
	zeqAIDialogueObservedInitialized[MAX_CLIENTS][MAX_CLIENTS];

static qboolean
	zeqAIDialogueObservedAlive[MAX_CLIENTS][MAX_CLIENTS];

static int
	zeqAIDialogueObservedTier[MAX_CLIENTS][MAX_CLIENTS];

/*
 * Un desafio escrito puede convertirse en una preferencia
 * temporal de objetivo. El bot no recibe lock-on forzado:
 * simplemente prioriza a este rival al quedar libre.
 */
static int
	zeqAIDialogueRequestedTarget[MAX_CLIENTS];

static int
	zeqAIDialogueRequestedTargetUntil[MAX_CLIENTS];

/*
 * Un comentario autonomo puede permitir una sola replica
 * del rival. El bot que responde no vuelve a abrir otra replica,
 * evitando conversaciones infinitas y command overflow.
 */
static int
	zeqAIDialoguePendingReplyTarget[MAX_CLIENTS];

/* Suceso real que originó la frase pendiente. */
static char
	zeqAIDialoguePendingEvent[MAX_CLIENTS][32];

/*
 * Memoria auditiva breve. Todos los bots conservan quién habló,
 * qué dijo y cuándo, aunque solamente uno pueda responder.
 */
static int
	zeqAIDialogueLastHeardSpeaker[MAX_CLIENTS];

static int
	zeqAIDialogueLastHeardTime[MAX_CLIENTS];

static char
	zeqAIDialogueLastHeardText[MAX_CLIENTS][MAX_SAY_TEXT];

/* Director de conversaciones ambientales, completamente local. */
static int
	zeqAIDialogueNextAmbientTime[MAX_CLIENTS];

static int
	zeqAIDialogueLastAmbientTopic[MAX_CLIENTS];

static int zeqAIDialogueAmbientGlobalUntil;

/* Evita que ambos participantes anuncien simultaneamente el mismo suceso. */
static int zeqAIDialogueReactiveGlobalUntil;

/*
 * El QVM no abre conexiones de red. Estos identificadores enlazan una
 * frase local pendiente con un proceso externo opcional. Una respuesta
 * solo puede reemplazar texto: las ordenes ya fueron resueltas localmente.
 */
static int
	zeqAIDialogueExternalRequestId[MAX_CLIENTS];

static int zeqAIDialogueNextExternalRequestId = 1;

/*
 * Ordenes sociales temporales emitidas por chat.
 */
static zeqAIDialogueOrder_t
	zeqAIDialogueOrder[MAX_CLIENTS];

static int
	zeqAIDialogueOrderIssuer[MAX_CLIENTS];

static int
	zeqAIDialogueOrderUntil[MAX_CLIENTS];

/*
 * Memoria social de sesion.
 *
 * Cada bot mantiene una opinion independiente de cada cliente.
 * relationship usa el rango -100 a 100.
 */
static int
	zeqAIDialogueRelationship[MAX_CLIENTS][MAX_CLIENTS];

static int
	zeqAIDialogueInteractionCount[MAX_CLIENTS][MAX_CLIENTS];

/*
 * Identidad observada en cada slot. Si el slot se reutiliza con
 * otro nombre, se limpia la columna para no heredar recuerdos.
 */
static char
	zeqAIDialogueRememberedClientName[MAX_CLIENTS][MAX_NETNAME];

/*
 * Memoria social persistente.
 *
 * El archivo se guarda mediante el sistema de archivos del motor,
 * dentro del directorio escribible del mod. La identidad se compone
 * del perfil de personalidad del bot y del nombre limpio del jugador.
 */
#define ZEQ_AI_SOCIAL_MEMORY_FILE \
	"zeq_ai_social_memory.dat"

#define ZEQ_AI_SOCIAL_MEMORY_VERSION \
	"ZEQAI_SOCIAL_MEMORY_V1"

#define ZEQ_AI_SOCIAL_MEMORY_MAX_RECORDS 256
#define ZEQ_AI_SOCIAL_MEMORY_FILE_SIZE 32768

/*
 * Registro reservado dentro del mismo archivo de memoria social.
 * La preferencia pertenece al jugador, no a un perfil de bot.
 */
#define ZEQ_AI_LANGUAGE_MEMORY_PROFILE \
	"__player_language__"

#define ZEQ_AI_LANGUAGE_MEMORY_PRIORITY 1000000

typedef struct {
	qboolean inUse;
	char profile[MAX_QPATH];
	char player[MAX_NETNAME];
	int score;
	int interactions;
} zeqAIPersistentSocialMemory_t;

static zeqAIPersistentSocialMemory_t
	zeqAIPersistentSocialMemory[
		ZEQ_AI_SOCIAL_MEMORY_MAX_RECORDS
	];

static qboolean zeqAIPersistentSocialMemoryLoaded;

/*
 * Indica si una pareja bot/jugador ya fue restaurada desde disco.
 */
static qboolean
	zeqAIDialogueRelationshipLoaded[MAX_CLIENTS][MAX_CLIENTS];

/*
 * Perfil que actualmente ocupa cada slot de bot. Si cambia,
 * se limpia la fila de memoria temporal antes de restaurar el
 * perfil correcto.
 */
static char
	zeqAIDialogueRememberedBotProfile[MAX_CLIENTS][MAX_QPATH];

/*
 * Buffer estatico para no reservar 32 KiB en la pila de la QVM.
 */
static char
	zeqAIPersistentSocialMemoryFileBuffer[
		ZEQ_AI_SOCIAL_MEMORY_FILE_SIZE
	];


static int ZEQ_AI_DialogueClientIndex(
	const gentity_t *entity
) {
	int clientNum;

	if ( !entity ) {
		return -1;
	}

	clientNum = (int)( entity - g_entities );

	if (
		clientNum < 0
		|| clientNum >= MAX_CLIENTS
	) {
		return -1;
	}

	return clientNum;
}


static qboolean ZEQ_AI_DialogueContains(
	const char *text,
	const char *word
) {
	if (
		!text
		|| !text[0]
		|| !word
		|| !word[0]
	) {
		return qfalse;
	}

	return Q_stristr( text, word )
		? qtrue
		: qfalse;
}


static qboolean ZEQ_AI_DialogueWordCharacter(
	int character
) {
	if (
		( character >= 'a' && character <= 'z' )
		|| ( character >= 'A' && character <= 'Z' )
		|| ( character >= '0' && character <= '9' )
		|| character == '_'
	) {
		return qtrue;
	}

	return qfalse;
}


/*
 * Busca una palabra completa. Es necesario para reconocer "para"
 * sin confundirla con "prepara" o "preparate".
 */
static qboolean ZEQ_AI_DialogueContainsWord(
	const char *text,
	const char *word
) {
	const char *match;
	int wordLength;

	if (
		!text
		|| !text[0]
		|| !word
		|| !word[0]
	) {
		return qfalse;
	}

	wordLength = strlen( word );
	match = text;

	while ( ( match = Q_stristr( match, word ) ) != NULL ) {
		if (
			(
				match == text
				|| !ZEQ_AI_DialogueWordCharacter(
					(int)(unsigned char)match[-1]
				)
			)
			&& !ZEQ_AI_DialogueWordCharacter(
				(int)(unsigned char)match[wordLength]
			)
		) {
			return qtrue;
		}

		match++;
	}

	return qfalse;
}


/* Classification-only folding: leaves the original chat and player names intact.
 * Accept Latin-1 and UTF-8 accents used by ES/PT clients. */
static void ZEQ_AI_DialogueFoldText(const char *text, char *output, int size) {
	int n, c;
	n = 0;
	if (!output || size <= 0) return;
	if (!text) { output[0] = 0; return; }
	while (*text && n < size-1) {
		c = (unsigned char)*text++;
		if (c == 0xc3 && (unsigned char)*text >= 0x80 && (unsigned char)*text <= 0xbf)
			c = 0xc0 + ((unsigned char)*text++ - 0x80);
		switch (c) {
			case 0xc0: case 0xc1: case 0xc2: case 0xc3: case 0xc4:
			case 0xe0: case 0xe1: case 0xe2: case 0xe3: case 0xe4: c='a'; break;
			case 0xc8: case 0xc9: case 0xca: case 0xcb:
			case 0xe8: case 0xe9: case 0xea: case 0xeb: c='e'; break;
			case 0xcc: case 0xcd: case 0xce: case 0xcf:
			case 0xec: case 0xed: case 0xee: case 0xef: c='i'; break;
			case 0xd2: case 0xd3: case 0xd4: case 0xd5: case 0xd6:
			case 0xf2: case 0xf3: case 0xf4: case 0xf5: case 0xf6: c='o'; break;
			case 0xd9: case 0xda: case 0xdb: case 0xdc:
			case 0xf9: case 0xfa: case 0xfb: case 0xfc: c='u'; break;
			case 0xc7: case 0xe7: c='c'; break;
			case 0xd1: case 0xf1: c='n'; break;
		}
		output[n++] = c;
	}
	output[n] = 0;
}

static zeqAIDialogueOrder_t
ZEQ_AI_DialogueDetectOrder(
	const char *text,
	qboolean *cancelOrder
) {
	char folded[MAX_SAY_TEXT];
	ZEQ_AI_DialogueFoldText(text,folded,sizeof(folded));
	text = folded;
	if ( cancelOrder ) {
		*cancelOrder = qfalse;
	}
	if (ZEQ_AI_DialogueContains(text,"pare de me seguir")
		|| ZEQ_AI_DialogueContains(text,"aja sozinho") || ZEQ_AI_DialogueContains(text,"continue lutando")) {
		if (cancelOrder) *cancelOrder = qtrue;
		return ZEQ_AI_DIALOGUE_ORDER_NONE;
	}
	if (((ZEQ_AI_DialogueContainsWord(text,"recue") || ZEQ_AI_DialogueContainsWord(text,"fuja"))
		&& ZEQ_AI_DialogueContains(text,"recuper")) || ZEQ_AI_DialogueContains(text,"recupere suas forcas"))
		return ZEQ_AI_DIALOGUE_ORDER_FLEE_RECOVER;
	if (ZEQ_AI_DialogueContainsWord(text,"transforme") || ZEQ_AI_DialogueContains(text,"aumente seu poder")
		|| ZEQ_AI_DialogueContains(text,"ative o kaioken")) return ZEQ_AI_DIALOGUE_ORDER_TRANSFORM;
	if (ZEQ_AI_DialogueContainsWord(text,"ajude") || ZEQ_AI_DialogueContainsWord(text,"ajuda")
		|| ZEQ_AI_DialogueContains(text,"me de cobertura"))
		return ZEQ_AI_DIALOGUE_ORDER_HELP;
	if (ZEQ_AI_DialogueContainsWord(text,"siga") || ZEQ_AI_DialogueContainsWord(text,"acompanhe")
		|| ZEQ_AI_DialogueContains(text,"me seguir"))
		return ZEQ_AI_DIALOGUE_ORDER_FOLLOW;
	if (ZEQ_AI_DialogueContainsWord(text,"espere") || ZEQ_AI_DialogueContains(text,"fique aqui"))
		return ZEQ_AI_DIALOGUE_ORDER_WAIT;

	if (
		ZEQ_AI_DialogueContains( text, "continua" )
		|| ZEQ_AI_DialogueContains( text, "resume" )
		|| ZEQ_AI_DialogueContains(
			text,
			"sigue luchando"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"vuelve a luchar"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"carry on"
		)
	) {
		if ( cancelOrder ) {
			*cancelOrder = qtrue;
		}

		return ZEQ_AI_DIALOGUE_ORDER_NONE;
	}

	/*
	 * Retirada de prueba y de combate. Se reconoce antes de FOLLOW y
	 * WAIT para que "huye y recuperate" no se reduzca a otra orden.
	 */
	if (
		(
			ZEQ_AI_DialogueContainsWord( text, "huye" )
			&& ZEQ_AI_DialogueContains( text, "recup" )
		)
		|| ZEQ_AI_DialogueContains( text, "huye y recuperate" )
		|| ZEQ_AI_DialogueContains( text, "huye y recupera" )
		|| ZEQ_AI_DialogueContains( text, "escapa y recuperate" )
		|| ZEQ_AI_DialogueContains( text, "retirate y recuperate" )
		|| ZEQ_AI_DialogueContains( text, "ve a recuperarte" )
		|| ZEQ_AI_DialogueContains( text, "flee and recover" )
		|| ZEQ_AI_DialogueContains( text, "retreat and recover" )
		|| ZEQ_AI_DialogueContains( text, "escape and recover" )
		|| ZEQ_AI_DialogueContains( text, "go recover" )
	) {
		return ZEQ_AI_DIALOGUE_ORDER_FLEE_RECOVER;
	}

	/*
	 * Orden explícita de transformación. Se traduce en el usercmd
	 * nativo BUTTON_POWERLEVEL + W y, por tanto, conserva todos los
	 * requisitos definidos por el tier del modelo.
	 */
	if (
		ZEQ_AI_DialogueContains( text, "usa el kaioken" )
		|| ZEQ_AI_DialogueContains( text, "usa kaioken" )
		|| ZEQ_AI_DialogueContains( text, "activa el kaioken" )
		|| ZEQ_AI_DialogueContains( text, "activa kaioken" )
		|| ZEQ_AI_DialogueContains( text, "transformate" )
		|| ZEQ_AI_DialogueContains( text, "sube de nivel" )
		|| ZEQ_AI_DialogueContains( text, "sube de tier" )
		|| ZEQ_AI_DialogueContains( text, "use kaioken" )
		|| ZEQ_AI_DialogueContains( text, "activate kaioken" )
		|| ZEQ_AI_DialogueContains( text, "transform now" )
		|| ZEQ_AI_DialogueContains( text, "power up a tier" )
	) {
		return ZEQ_AI_DIALOGUE_ORDER_TRANSFORM;
	}

	/*
	 * Invitación coordinada a un choque de poderes.
	 *
	 * Se reconoce antes que las demás órdenes para que frases
	 * completas como "veamos si puedes con este poder" no se
	 * interpreten como un desafío de combate normal.
	 */
	if (
		ZEQ_AI_DialogueContains(
			text,
			"choque de poderes"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"choque de poder"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"choquemos poderes"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"veamos si puedes con este poder"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"a ver si puedes con este poder"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"responde a este poder"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"beam struggle"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"power clash"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"clash powers"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"let's clash"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"lets clash"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"see if you can handle this power"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"answer this power"
		)
	) {
		return ZEQ_AI_DIALOGUE_ORDER_POWER_STRUGGLE;
	}

	/*
	 * Peticion de apoyo de equipo. Se procesa antes de FOLLOW para
	 * que "help me" no se reduzca a una simple orden de movimiento.
	 */
	if (
		ZEQ_AI_DialogueContainsWord( text, "ayuda" )
		|| ZEQ_AI_DialogueContains( text, "ayudame" )
		|| ZEQ_AI_DialogueContains( text, "necesito ayuda" )
		|| ZEQ_AI_DialogueContains( text, "ven a ayudarme" )
		|| ZEQ_AI_DialogueContains( text, "cubreme" )
		|| ZEQ_AI_DialogueContains( text, "help me" )
		|| ZEQ_AI_DialogueContains( text, "need help" )
		|| ZEQ_AI_DialogueContains( text, "need backup" )
		|| ZEQ_AI_DialogueContains( text, "cover me" )
		|| ZEQ_AI_DialogueContainsWord( text, "help" )
	) {
		return ZEQ_AI_DIALOGUE_ORDER_HELP;
	}

	/*
	 * "gueme" tambien coincide con "sigueme" cuando el jugador
	 * utiliza una vocal acentuada que el parser conserva.
	 */
	if (
		ZEQ_AI_DialogueContains( text, "sigueme" )
		|| ZEQ_AI_DialogueContains( text, "gueme" )
		|| ZEQ_AI_DialogueContainsWord( text, "sigue" )
		|| ZEQ_AI_DialogueContainsWord( text, "seguir" )
        || ZEQ_AI_DialogueContains( text, "me siga" )
        || ZEQ_AI_DialogueContains( text, "siga-me" )
        || ZEQ_AI_DialogueContains( text, "vem comigo" )
		|| ZEQ_AI_DialogueContains(
			text,
			"ven conmigo"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"follow me"
		)
		|| ZEQ_AI_DialogueContainsWord( text, "follow" )
	) {
		return ZEQ_AI_DIALOGUE_ORDER_FOLLOW;
	}

	if (
		ZEQ_AI_DialogueContains( text, "espera" )
		|| ZEQ_AI_DialogueContainsWord( text, "quieto" )
		|| ZEQ_AI_DialogueContainsWord( text, "detente" )
        || ZEQ_AI_DialogueContainsWord( text, "pare" )
        || ZEQ_AI_DialogueContainsWord( text, "espere" )
		|| ZEQ_AI_DialogueContainsWord( text, "para" )
		|| ZEQ_AI_DialogueContainsWord( text, "parate" )
		|| ZEQ_AI_DialogueContainsWord( text, "rate" )
		|| ZEQ_AI_DialogueContains(
			text,
			"no te muevas"
		)
		|| ZEQ_AI_DialogueContainsWord( text, "stay" )
		|| ZEQ_AI_DialogueContainsWord( text, "wait" )
		|| ZEQ_AI_DialogueContainsWord( text, "stop" )
		|| ZEQ_AI_DialogueContainsWord( text, "halt" )
		|| ZEQ_AI_DialogueContains(
			text,
			"hold position"
		)
	) {
		return ZEQ_AI_DIALOGUE_ORDER_WAIT;
	}

	return ZEQ_AI_DIALOGUE_ORDER_NONE;
}


static const char *ZEQ_AI_DialogueOrderResponse(
	zeqAIDialogueOrder_t order,
	qboolean cancelOrder,
	zeqAIDialogueLanguage_t language
) {
	if ( language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE ) {
		if (cancelOrder) return "Entendido. Voltarei a agir por conta propria.";
		switch (order) {
			case ZEQ_AI_DIALOGUE_ORDER_FOLLOW: return "Entendido. Vou seguir voce.";
			case ZEQ_AI_DIALOGUE_ORDER_WAIT: return "Tudo bem. Vou esperar aqui.";
			case ZEQ_AI_DIALOGUE_ORDER_HELP: return "Estou a caminho. Vou dar cobertura.";
			case ZEQ_AI_DIALOGUE_ORDER_POWER_STRUGGLE: return "Aceito. Prepare seu poder.";
			case ZEQ_AI_DIALOGUE_ORDER_TRANSFORM: return "Entendido. Vou aumentar meu poder.";
			case ZEQ_AI_DIALOGUE_ORDER_FLEE_RECOVER: return "Entendido. Vou recuar e me recuperar.";
			default: return "Entendido.";
		}
	}
	if ( language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH ) {
		if ( cancelOrder ) {
			return "Understood. I will act on my own again.";
		}

		if ( order == ZEQ_AI_DIALOGUE_ORDER_FOLLOW ) {
			return "Understood. I'll follow you.";
		}

		if ( order == ZEQ_AI_DIALOGUE_ORDER_WAIT ) {
			return "All right. I'll wait here.";
		}

		if ( order == ZEQ_AI_DIALOGUE_ORDER_HELP ) {
			return "I'm coming. I'll cover you.";
		}

		if (
			order
				== ZEQ_AI_DIALOGUE_ORDER_POWER_STRUGGLE
		) {
			return "I accept. Prepare your power.";
		}

		if ( order == ZEQ_AI_DIALOGUE_ORDER_TRANSFORM ) {
			return "Understood. I'll raise my power.";
		}

		if ( order == ZEQ_AI_DIALOGUE_ORDER_FLEE_RECOVER ) {
			return "Understood. I'll fall back and recover.";
		}

		return "Understood.";
	}

	if ( cancelOrder ) {
		return "Entendido. Volvere a actuar por mi cuenta.";
	}

	if ( order == ZEQ_AI_DIALOGUE_ORDER_FOLLOW ) {
		return "Entendido. Te seguire.";
	}

	if ( order == ZEQ_AI_DIALOGUE_ORDER_WAIT ) {
		return "De acuerdo. Esperare aqui.";
	}

	if ( order == ZEQ_AI_DIALOGUE_ORDER_HELP ) {
		return "Voy en camino. Te cubrire.";
	}

	if (
		order == ZEQ_AI_DIALOGUE_ORDER_POWER_STRUGGLE
	) {
		return "Acepto. Prepara tu poder.";
	}

	if ( order == ZEQ_AI_DIALOGUE_ORDER_TRANSFORM ) {
		return "Entendido. Aumentare mi poder.";
	}

	if ( order == ZEQ_AI_DIALOGUE_ORDER_FLEE_RECOVER ) {
		return "Entendido. Me retirare para recuperarme.";
	}

	return "Entendido.";
}


static zeqAIDialogueLanguage_t
ZEQ_AI_DialogueDetectLanguage(
	const char *text,
	zeqAIDialogueLanguage_t fallbackLanguage
) {
	int spanishScore;
	int englishScore;
	int portugueseScore, i;
	char folded[MAX_SAY_TEXT];
	static const char *markers[] = {"ola","oi","voce","voces","obrigado","obrigada",
		"lembra","lembro","ajuda","ajude","siga","lutar","treinar","transforme","recupere","nao","sou"};
	ZEQ_AI_DialogueFoldText(text,folded,sizeof(folded));
	text = folded;
	portugueseScore = 0;
	for (i=0;i<sizeof(markers)/sizeof(markers[0]);i++)
		if (ZEQ_AI_DialogueContainsWord(text,markers[i])) portugueseScore += 3;

	spanishScore = 0;
	englishScore = 0;

	if (
		ZEQ_AI_DialogueContains( text, "hola" )
		|| ZEQ_AI_DialogueContains( text, "buenas" )
		|| ZEQ_AI_DialogueContains( text, "saludos" )
	) {
		spanishScore += 3;
	}

	if (
		ZEQ_AI_DialogueContains( text, "gracias" )
		|| ZEQ_AI_DialogueContains( text, "bien jugado" )
		|| ZEQ_AI_DialogueContains( text, "buena pelea" )
	) {
		spanishScore += 3;
	}

	if (
		ZEQ_AI_DialogueContains( text, "pelea" )
		|| ZEQ_AI_DialogueContains( text, "pelear" )
		|| ZEQ_AI_DialogueContains( text, "combate" )
		|| ZEQ_AI_DialogueContains( text, "lucha" )
		|| ZEQ_AI_DialogueContains( text, "entrena" )
		|| ZEQ_AI_DialogueContains(
			text,
			"choque de poder"
		)
	) {
		spanishScore += 2;
	}

	if (
		ZEQ_AI_DialogueContains( text, "como estas" )
		|| ZEQ_AI_DialogueContains( text, "estas bien" )
		|| ZEQ_AI_DialogueContains( text, "estas listo" )
	) {
		spanishScore += 3;
	}

	if (
		ZEQ_AI_DialogueContains( text, "cobarde" )
		|| ZEQ_AI_DialogueContains( text, "debil" )
		|| ZEQ_AI_DialogueContains( text, "herido" )
		|| ZEQ_AI_DialogueContains( text, "cansado" )
	) {
		spanishScore += 2;
	}

	if (
		ZEQ_AI_DialogueContains( text, "eres" )
		|| ZEQ_AI_DialogueContains( text, "estas" )
		|| ZEQ_AI_DialogueContains( text, "puedes" )
		|| ZEQ_AI_DialogueContains( text, "quiero" )
		|| ZEQ_AI_DialogueContains( text, "sigueme" )
		|| ZEQ_AI_DialogueContainsWord( text, "espera" )
		|| ZEQ_AI_DialogueContainsWord( text, "detente" )
		|| ZEQ_AI_DialogueContainsWord( text, "para" )
	) {
		spanishScore++;
	}

	if (
		ZEQ_AI_DialogueContains( text, "hello" )
		|| ZEQ_AI_DialogueContains( text, "hey" )
		|| ZEQ_AI_DialogueContains( text, " hi" )
		|| ZEQ_AI_DialogueContains( text, "good morning" )
	) {
		englishScore += 3;
	}

	if (
		ZEQ_AI_DialogueContains( text, "thanks" )
		|| ZEQ_AI_DialogueContains( text, "thank you" )
		|| ZEQ_AI_DialogueContains( text, "good game" )
		|| ZEQ_AI_DialogueContains( text, "good fight" )
	) {
		englishScore += 3;
	}

	if (
		ZEQ_AI_DialogueContains( text, "fight" )
		|| ZEQ_AI_DialogueContains( text, "battle" )
		|| ZEQ_AI_DialogueContains( text, "train" )
		|| ZEQ_AI_DialogueContains( text, "challenge" )
		|| ZEQ_AI_DialogueContains( text, "beam" )
		|| ZEQ_AI_DialogueContains( text, "clash" )
	) {
		englishScore += 2;
	}

	if (
		ZEQ_AI_DialogueContains( text, "how are you" )
		|| ZEQ_AI_DialogueContains( text, "are you ok" )
		|| ZEQ_AI_DialogueContains( text, "are you ready" )
	) {
		englishScore += 3;
	}

	if (
		ZEQ_AI_DialogueContains( text, "coward" )
		|| ZEQ_AI_DialogueContains( text, "weak" )
		|| ZEQ_AI_DialogueContains( text, "hurt" )
		|| ZEQ_AI_DialogueContains( text, "tired" )
	) {
		englishScore += 2;
	}

	if (
		ZEQ_AI_DialogueContains( text, "you" )
		|| ZEQ_AI_DialogueContains( text, "your" )
		|| ZEQ_AI_DialogueContains( text, "want" )
		|| ZEQ_AI_DialogueContains( text, "ready" )
		|| ZEQ_AI_DialogueContains( text, "follow me" )
		|| ZEQ_AI_DialogueContainsWord( text, "wait" )
		|| ZEQ_AI_DialogueContainsWord( text, "stop" )
		|| ZEQ_AI_DialogueContainsWord( text, "stay" )
		|| ZEQ_AI_DialogueContainsWord( text, "halt" )
	) {
		englishScore++;
	}

	if (
		ZEQ_AI_DialogueContains( text, "help" )
		|| ZEQ_AI_DialogueContains( text, "backup" )
		|| ZEQ_AI_DialogueContains( text, "cover me" )
	) {
		englishScore += 3;
	}

	if (
		ZEQ_AI_DialogueContains( text, "ayuda" )
		|| ZEQ_AI_DialogueContains( text, "cubreme" )
	) {
		spanishScore += 3;
	}

	if (portugueseScore > englishScore && portugueseScore > spanishScore)
		return ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE;
	/* Shared words such as combate must not override an explicit PT preference. */
	if (fallbackLanguage == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE
		&& portugueseScore >= englishScore && portugueseScore >= spanishScore)
		return fallbackLanguage;
	if (fallbackLanguage == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE
		&& englishScore < 3 && spanishScore < 3) return fallbackLanguage;
	if ( englishScore > spanishScore && englishScore > portugueseScore ) {
		return ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH;
	}

	if ( spanishScore > englishScore && spanishScore > portugueseScore ) {
		return ZEQ_AI_DIALOGUE_LANGUAGE_SPANISH;
	}

	/*
	 * Un mensaje ambiguo como "Goku" no debe borrar el idioma
	 * aprendido durante una conversación anterior.
	 */
	return fallbackLanguage;
}


static const char *ZEQ_AI_DialogueLanguageName(
	zeqAIDialogueLanguage_t language
) {
	if ( language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE ) return "portugues";
	if ( language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH ) {
		return "ingles";
	}

	return "espanol";
}


static zeqAIDialogueIntent_t
ZEQ_AI_DialogueDetectIntent(
	const char *text
) {
	char folded[MAX_SAY_TEXT];
	ZEQ_AI_DialogueFoldText(text,folded,sizeof(folded));
	text = folded;
	if (ZEQ_AI_DialogueContainsWord(text,"lembra") || ZEQ_AI_DialogueContainsWord(text,"lembro")
		|| ZEQ_AI_DialogueContains(text,"me conhece")) return ZEQ_AI_DIALOGUE_MEMORY;
	if (ZEQ_AI_DialogueContainsWord(text,"covarde") || ZEQ_AI_DialogueContainsWord(text,"fraco"))
		return ZEQ_AI_DIALOGUE_INSULT;
	if (ZEQ_AI_DialogueContainsWord(text,"obrigado") || ZEQ_AI_DialogueContainsWord(text,"obrigada")
		|| ZEQ_AI_DialogueContains(text,"bom combate")) return ZEQ_AI_DIALOGUE_ACKNOWLEDGEMENT;
	if (ZEQ_AI_DialogueContains(text,"como voce esta") || ZEQ_AI_DialogueContains(text,"tudo bem")
		|| ZEQ_AI_DialogueContains(text,"esta pronto") || ZEQ_AI_DialogueContainsWord(text,"ferido"))
		return ZEQ_AI_DIALOGUE_STATUS;
	if (ZEQ_AI_DialogueContainsWord(text,"lutar") || ZEQ_AI_DialogueContainsWord(text,"treinar")
		|| ZEQ_AI_DialogueContainsWord(text,"luta")) return ZEQ_AI_DIALOGUE_CHALLENGE;
	if (ZEQ_AI_DialogueContainsWord(text,"oi") || ZEQ_AI_DialogueContainsWord(text,"ola")
		|| ZEQ_AI_DialogueContains(text,"bom dia") || ZEQ_AI_DialogueContains(text,"boa tarde")
		|| ZEQ_AI_DialogueContains(text,"boa noite")) return ZEQ_AI_DIALOGUE_GREETING;
	if (
		ZEQ_AI_DialogueContains(
			text,
			"te acuerdas"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"recuerdas"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"me conoces"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"remember me"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"do you remember"
		)
		|| ZEQ_AI_DialogueContains(
			text,
			"do you know me"
		)
	) {
		return ZEQ_AI_DIALOGUE_MEMORY;
	}

	if (
		ZEQ_AI_DialogueContains( text, "cobarde" )
		|| ZEQ_AI_DialogueContains( text, "debil" )
		|| ZEQ_AI_DialogueContains( text, "miedo" )
		|| ZEQ_AI_DialogueContains( text, "inutil" )
		|| ZEQ_AI_DialogueContains( text, "malo" )
		|| ZEQ_AI_DialogueContains( text, "weak" )
		|| ZEQ_AI_DialogueContains( text, "coward" )
		|| ZEQ_AI_DialogueContains( text, "useless" )
		|| ZEQ_AI_DialogueContains( text, "bad fighter" )
	) {
		return ZEQ_AI_DIALOGUE_INSULT;
	}

	if (
		ZEQ_AI_DialogueContains( text, "pelea" )
		|| ZEQ_AI_DialogueContains( text, "pelear" )
		|| ZEQ_AI_DialogueContains( text, "combate" )
		|| ZEQ_AI_DialogueContains( text, "lucha" )
		|| ZEQ_AI_DialogueContains( text, "fight" )
		|| ZEQ_AI_DialogueContains( text, "battle" )
		|| ZEQ_AI_DialogueContains( text, "challenge" )
		|| ZEQ_AI_DialogueContains( text, "train" )
		|| ZEQ_AI_DialogueContains( text, "entrena" )
		|| ZEQ_AI_DialogueContains( text, "entrenar" )
	) {
		return ZEQ_AI_DIALOGUE_CHALLENGE;
	}

	if (
		ZEQ_AI_DialogueContains( text, "gracias" )
		|| ZEQ_AI_DialogueContains( text, "bien jugado" )
		|| ZEQ_AI_DialogueContains( text, "buena pelea" )
		|| ZEQ_AI_DialogueContains( text, "increible" )
		|| ZEQ_AI_DialogueContains( text, "genial" )
		|| ZEQ_AI_DialogueContains( text, "fuerte" )
		|| ZEQ_AI_DialogueContains( text, "thanks" )
		|| ZEQ_AI_DialogueContains( text, "thank you" )
		|| ZEQ_AI_DialogueContains( text, "good game" )
		|| ZEQ_AI_DialogueContains( text, "good fight" )
		|| ZEQ_AI_DialogueContains( text, "amazing" )
		|| ZEQ_AI_DialogueContains( text, "great" )
		|| ZEQ_AI_DialogueContains( text, "strong" )
	) {
		return ZEQ_AI_DIALOGUE_ACKNOWLEDGEMENT;
	}

	if (
		ZEQ_AI_DialogueContains( text, "como estas" )
		|| ZEQ_AI_DialogueContains( text, "estas bien" )
		|| ZEQ_AI_DialogueContains( text, "estas listo" )
		|| ZEQ_AI_DialogueContains( text, "herido" )
		|| ZEQ_AI_DialogueContains( text, "cansado" )
		|| ZEQ_AI_DialogueContains( text, "tu vida" )
		|| ZEQ_AI_DialogueContains( text, "tu ki" )
		|| ZEQ_AI_DialogueContains( text, "how are you" )
		|| ZEQ_AI_DialogueContains( text, "are you ok" )
		|| ZEQ_AI_DialogueContains( text, "are you ready" )
		|| ZEQ_AI_DialogueContains( text, "hurt" )
		|| ZEQ_AI_DialogueContains( text, "tired" )
		|| ZEQ_AI_DialogueContains( text, "your health" )
		|| ZEQ_AI_DialogueContains( text, "your ki" )
	) {
		return ZEQ_AI_DIALOGUE_STATUS;
	}

	if (
		ZEQ_AI_DialogueContains( text, "hola" )
		|| ZEQ_AI_DialogueContains( text, "hello" )
		|| ZEQ_AI_DialogueContains( text, "buenas" )
		|| ZEQ_AI_DialogueContains( text, "saludos" )
		|| ZEQ_AI_DialogueContains( text, "hey" )
		|| ZEQ_AI_DialogueContains( text, " hi" )
		|| ZEQ_AI_DialogueContains( text, "good morning" )
	) {
		return ZEQ_AI_DIALOGUE_GREETING;
	}

	return ZEQ_AI_DIALOGUE_GENERIC;
}


static zeqAIDialogueContext_t
ZEQ_AI_DialogueGetContext(
	const gentity_t *bot
) {
	int maximumPower;
	int currentHealth;

	if ( !bot || !bot->client ) {
		return ZEQ_AI_DIALOGUE_CONTEXT_NORMAL;
	}

	if ( ZEQ_AI_IsRecovering( bot ) ) {
		return ZEQ_AI_DIALOGUE_CONTEXT_RECOVERY;
	}

	if ( bot->client->ps.lockedTarget > 0 ) {
		return ZEQ_AI_DIALOGUE_CONTEXT_COMBAT;
	}

	maximumPower =
		bot->client->ps.powerLevel[plMaximum];

	currentHealth =
		bot->client->ps.powerLevel[plHealth];

	if (
		maximumPower > 0
		&& currentHealth * 100
			< maximumPower * 60
	) {
		return ZEQ_AI_DIALOGUE_CONTEXT_INJURED;
	}

	return ZEQ_AI_DIALOGUE_CONTEXT_NORMAL;
}


static const char *ZEQ_AI_DialogueContextName(
	zeqAIDialogueContext_t context
) {
	switch ( context ) {
		case ZEQ_AI_DIALOGUE_CONTEXT_COMBAT:
			return "combate";

		case ZEQ_AI_DIALOGUE_CONTEXT_RECOVERY:
			return "recuperacion";

		case ZEQ_AI_DIALOGUE_CONTEXT_INJURED:
			return "herido";

		case ZEQ_AI_DIALOGUE_CONTEXT_NORMAL:
		default:
			return "normal";
	}
}


static void ZEQ_AI_DialogueHexEncode(
	const char *source,
	char *destination,
	int destinationSize
) {
	static const char digits[] = "0123456789ABCDEF";
	unsigned char value;
	int sourceIndex;
	int destinationIndex;

	if ( !destination || destinationSize <= 0 ) {
		return;
	}

	destination[0] = '\0';

	if ( !source ) {
		return;
	}

	destinationIndex = 0;

	for ( sourceIndex = 0; source[sourceIndex]; sourceIndex++ ) {
		if ( destinationIndex + 2 >= destinationSize ) {
			break;
		}

		value = (unsigned char)source[sourceIndex];
		destination[destinationIndex++] = digits[value >> 4];
		destination[destinationIndex++] = digits[value & 15];
	}

	destination[destinationIndex] = '\0';
}


static void ZEQ_AI_DialogueSanitizeExternalText(
	const char *source,
	char *destination,
	int destinationSize
) {
	unsigned char value;
	int sourceIndex;
	int destinationIndex;

	if ( !destination || destinationSize <= 0 ) {
		return;
	}

	destination[0] = '\0';

	if ( !source ) {
		return;
	}

	destinationIndex = 0;

	for ( sourceIndex = 0; source[sourceIndex]; sourceIndex++ ) {
		value = (unsigned char)source[sourceIndex];

		if (
			value < 32
			|| value == '"'
			|| value == '\\'
			|| value == ';'
		) {
			continue;
		}

		if ( destinationIndex + 1 >= destinationSize ) {
			break;
		}

		destination[destinationIndex++] = (char)value;
	}

	destination[destinationIndex] = '\0';
}


static void ZEQ_AI_DialogueEmitExternalRequest(
	int requestId,
	gentity_t *bot,
	gentity_t *speaker,
	zeqAIDialogueLanguage_t language,
	zeqAIDialogueContext_t context,
	const char *eventName,
	const char *text
) {
	const zeqAIPersonality_t *personality;
	const zeqAIPersonality_t *speakerPersonality;
	char botName[MAX_NETNAME];
	char speakerName[MAX_NETNAME];
	char personalityIdHex[( MAX_QPATH * 2 ) + 1];
	char personalityNameHex[( MAX_NETNAME * 2 ) + 1];
	char botNameHex[( MAX_NETNAME * 2 ) + 1];
	char speakerNameHex[( MAX_NETNAME * 2 ) + 1];
	char speakerPersonalityIdHex[( MAX_QPATH * 2 ) + 1];
	char speakerPersonalityNameHex[( MAX_NETNAME * 2 ) + 1];
	char textHex[ZEQ_AI_LLM_MAX_HEX_TEXT];
	int relationship;
	int speakerIsBot;

	if ( !bot || !bot->client || !speaker || !speaker->client ) {
		return;
	}

	Q_strncpyz(
		botName,
		bot->client->pers.netname,
		sizeof( botName )
	);

	Q_strncpyz(
		speakerName,
		speaker->client->pers.netname,
		sizeof( speakerName )
	);

	Q_CleanStr( botName );
	Q_CleanStr( speakerName );

	personality = ZEQ_AI_PersonalityGet( bot );
	speakerIsBot =
		( speaker->r.svFlags & SVF_BOT ) ? 1 : 0;
	speakerPersonality =
		speakerIsBot
			? ZEQ_AI_PersonalityGet( speaker )
			: NULL;

	ZEQ_AI_DialogueHexEncode(
		personality && personality->id
			? personality->id
			: "default",
		personalityIdHex,
		sizeof( personalityIdHex )
	);

	ZEQ_AI_DialogueHexEncode(
		personality && personality->displayName
			? personality->displayName
			: botName,
		personalityNameHex,
		sizeof( personalityNameHex )
	);

	ZEQ_AI_DialogueHexEncode(
		botName,
		botNameHex,
		sizeof( botNameHex )
	);

	ZEQ_AI_DialogueHexEncode(
		speakerName,
		speakerNameHex,
		sizeof( speakerNameHex )
	);

	ZEQ_AI_DialogueHexEncode(
		speakerPersonality && speakerPersonality->id
			? speakerPersonality->id
			: "",
		speakerPersonalityIdHex,
		sizeof( speakerPersonalityIdHex )
	);

	ZEQ_AI_DialogueHexEncode(
		speakerPersonality && speakerPersonality->displayName
			? speakerPersonality->displayName
			: speakerName,
		speakerPersonalityNameHex,
		sizeof( speakerPersonalityNameHex )
	);

	ZEQ_AI_DialogueHexEncode(
		text,
		textHex,
		sizeof( textHex )
	);

	relationship =
		ZEQ_AI_DialogueRelationshipScore(
			bot,
			speaker
		);

	ZEQ_AI_ImportantPrintf(
		"ASC_LLM_REQUEST id=%d bot=%d speaker=%d speaker_is_bot=%d language=%s context=%s event=%s relation=%d personality_id_hex=%s personality_name_hex=%s bot_name_hex=%s speaker_name_hex=%s speaker_personality_id_hex=%s speaker_personality_name_hex=%s text_hex=%s\n",
		requestId,
		(int)( bot - g_entities ),
		(int)( speaker - g_entities ),
		speakerIsBot,
		ZEQ_AI_DialogueLanguageName( language ),
		ZEQ_AI_DialogueContextName( context ),
		eventName && eventName[0] ? eventName : "direct",
		relationship,
		personalityIdHex,
		personalityNameHex,
		botNameHex,
		speakerNameHex,
		speakerPersonalityIdHex,
		speakerPersonalityNameHex,
		textHex
	);
}


qboolean ZEQ_AI_DialogueQueueExternalReply(
	int requestId,
	int botClientNum,
	const char *text,
	int delayMs
) {
	gentity_t *bot;
	char sanitized[MAX_SAY_TEXT];

	if (
		requestId <= 0
		|| botClientNum < 0
		|| botClientNum >= level.maxclients
		|| !text
		|| !text[0]
	) {
		return qfalse;
	}

	bot = &g_entities[botClientNum];

	if (
		!bot->inuse
		|| !bot->client
		|| bot->client->pers.connected != CON_CONNECTED
		|| !( bot->r.svFlags & SVF_BOT )
		|| zeqAIDialogueExternalRequestId[botClientNum]
			!= requestId
		|| !zeqAIDialoguePendingText[botClientNum][0]
	) {
		return qfalse;
	}

	ZEQ_AI_DialogueSanitizeExternalText(
		text,
		sanitized,
		sizeof( sanitized )
	);

	if ( !sanitized[0] ) {
		return qfalse;
	}

	if ( delayMs < ZEQ_AI_LLM_MIN_REPLY_DELAY ) {
		delayMs = ZEQ_AI_LLM_MIN_REPLY_DELAY;
	} else if ( delayMs > ZEQ_AI_LLM_MAX_REPLY_DELAY ) {
		delayMs = ZEQ_AI_LLM_MAX_REPLY_DELAY;
	}

	Q_strncpyz(
		zeqAIDialoguePendingText[botClientNum],
		sanitized,
		sizeof( zeqAIDialoguePendingText[botClientNum] )
	);

	Q_strncpyz(
		zeqAIDialogueLastText[botClientNum],
		sanitized,
		sizeof( zeqAIDialogueLastText[botClientNum] )
	);

	zeqAIDialoguePendingReplyTarget[botClientNum] = -1;
	zeqAIDialogueSpeakTime[botClientNum] =
		level.time + delayMs;
	zeqAIDialogueCooldownUntil[botClientNum] =
		zeqAIDialogueSpeakTime[botClientNum]
		+ ZEQ_AI_DIALOGUE_COOLDOWN;
	zeqAIDialogueExternalRequestId[botClientNum] = 0;

	G_Printf(
		"ASC LLM: respuesta %d aceptada para bot %d en %d ms\n",
		requestId,
		botClientNum,
		delayMs
	);

	return qtrue;
}


static zeqAIDialogueBank_t *
ZEQ_AI_DialogueGetBank(
	const zeqAIPersonality_t *personality,
	zeqAIDialogueLanguage_t language
) {
	if ( language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE ) {
		if (personality) {
			if (!Q_stricmp(personality->id, "goku")) return &zeqAIPortugueseGokuBank;
			if (!Q_stricmp(personality->id, "vegeta")) return &zeqAIPortugueseVegetaBank;
			if (!Q_stricmp(personality->id, "piccolo")) return &zeqAIPortuguesePiccoloBank;
			if (!Q_stricmp(personality->id, "freezer")) return &zeqAIPortugueseFreezerBank;
		}
		return &zeqAIPortugueseDefaultBank;
	}
	if ( language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH ) {
		if ( personality ) {
			if ( !Q_stricmp( personality->id, "goku" ) ) {
				return &zeqAIEnglishGokuBank;
			}

			if ( !Q_stricmp( personality->id, "vegeta" ) ) {
				return &zeqAIEnglishVegetaBank;
			}

			if ( !Q_stricmp( personality->id, "piccolo" ) ) {
				return &zeqAIEnglishPiccoloBank;
			}

			if ( !Q_stricmp( personality->id, "freezer" ) ) {
				return &zeqAIEnglishFreezerBank;
			}
		}

		return &zeqAIEnglishDefaultBank;
	}

	if ( personality ) {
		if ( !Q_stricmp( personality->id, "goku" ) ) {
			return &zeqAIGokuBank;
		}

		if ( !Q_stricmp( personality->id, "vegeta" ) ) {
			return &zeqAIVegetaBank;
		}

		if ( !Q_stricmp( personality->id, "piccolo" ) ) {
			return &zeqAIPiccoloBank;
		}

		if ( !Q_stricmp( personality->id, "freezer" ) ) {
			return &zeqAIFreezerBank;
		}
	}

	return &zeqAIDefaultBank;
}

static zeqAIDialogueEventBank_t *
ZEQ_AI_DialogueGetEventBank(
	const zeqAIPersonality_t *personality,
	zeqAIDialogueLanguage_t language
) {
	if ( language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE ) {
		if (personality) {
			if (!Q_stricmp(personality->id, "goku")) return &zeqAIPortugueseGokuEventBank;
			if (!Q_stricmp(personality->id, "vegeta")) return &zeqAIPortugueseVegetaEventBank;
			if (!Q_stricmp(personality->id, "piccolo")) return &zeqAIPortuguesePiccoloEventBank;
			if (!Q_stricmp(personality->id, "freezer")) return &zeqAIPortugueseFreezerEventBank;
		}
		return &zeqAIPortugueseDefaultEventBank;
	}
	if ( language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH ) {
		if ( personality ) {
			if ( !Q_stricmp( personality->id, "goku" ) ) {
				return &zeqAIEnglishGokuEventBank;
			}

			if ( !Q_stricmp( personality->id, "vegeta" ) ) {
				return &zeqAIEnglishVegetaEventBank;
			}

			if ( !Q_stricmp( personality->id, "piccolo" ) ) {
				return &zeqAIEnglishPiccoloEventBank;
			}

			if ( !Q_stricmp( personality->id, "freezer" ) ) {
				return &zeqAIEnglishFreezerEventBank;
			}
		}

		return &zeqAIEnglishDefaultEventBank;
	}

	if ( personality ) {
		if ( !Q_stricmp( personality->id, "goku" ) ) {
			return &zeqAIGokuEventBank;
		}

		if ( !Q_stricmp( personality->id, "vegeta" ) ) {
			return &zeqAIVegetaEventBank;
		}

		if ( !Q_stricmp( personality->id, "piccolo" ) ) {
			return &zeqAIPiccoloEventBank;
		}

		if ( !Q_stricmp( personality->id, "freezer" ) ) {
			return &zeqAIFreezerEventBank;
		}
	}

	return &zeqAIDefaultEventBank;
}


static const char *ZEQ_AI_DialogueChooseLine(
	int clientNum,
	const char **lines,
	int lineCount,
	zeqAIDialogueIntent_t intent,
	zeqAIDialogueContext_t context
) {
	const char *result;
	int selection;

	if (
		!lines
		|| lineCount <= 0
	) {
		if (clientNum >= 0 && clientNum < MAX_CLIENTS) {
			if (zeqAIDialoguePreferredLanguage[clientNum] == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE)
				return "Estou ouvindo.";
			if (zeqAIDialoguePreferredLanguage[clientNum] == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH)
				return "I am listening.";
		}
		return "Te escucho.";
	}

	selection =
		(
			level.time / 100
			+ clientNum * 17
			+ (int)intent * 7
			+ (int)context * 13
		) % lineCount;

	result = lines[selection];

	/*
	 * Si el calculo eligio exactamente la frase anterior,
	 * avanzar una posicion dentro del mismo banco.
	 */
	if (
		lineCount > 1
		&& zeqAIDialogueLastText[clientNum][0]
		&& !Q_stricmp(
			result,
			zeqAIDialogueLastText[clientNum]
		)
	) {
		selection = ( selection + 1 ) % lineCount;
		result = lines[selection];
	}

	return result;
}


static const char *ZEQ_AI_DialogueResponse(
	int clientNum,
	const zeqAIPersonality_t *personality,
	zeqAIDialogueIntent_t intent,
	zeqAIDialogueContext_t context,
	zeqAIDialogueLanguage_t language
) {
	zeqAIDialogueBank_t *bank;
	const char **lines;
	int lineCount;

	bank = ZEQ_AI_DialogueGetBank(
		personality,
		language
	);
	
	switch ( intent ) {
		case ZEQ_AI_DIALOGUE_GREETING:
			lines = bank->greeting;
			lineCount = bank->greetingCount;
			break;

		case ZEQ_AI_DIALOGUE_CHALLENGE:
			lines = bank->challenge;
			lineCount = bank->challengeCount;
			break;

		case ZEQ_AI_DIALOGUE_INSULT:
			lines = bank->insult;
			lineCount = bank->insultCount;
			break;

		case ZEQ_AI_DIALOGUE_ACKNOWLEDGEMENT:
			lines = bank->acknowledgement;
			lineCount = bank->acknowledgementCount;
			break;

		case ZEQ_AI_DIALOGUE_STATUS:
			lines = bank->status;
			lineCount = bank->statusCount;
			break;

		case ZEQ_AI_DIALOGUE_GENERIC:
		default:
			lines = bank->generic;
			lineCount = bank->genericCount;
			break;
	}

	/*
	 * Los insultos y elogios conservan su respuesta emocional.
	 * Las preguntas normales, saludos, desafios y preguntas de
	 * estado pueden reflejar lo que el bot esta haciendo ahora.
	 */
	if (
		intent != ZEQ_AI_DIALOGUE_INSULT
		&& intent != ZEQ_AI_DIALOGUE_ACKNOWLEDGEMENT
	) {
		if (
			context == ZEQ_AI_DIALOGUE_CONTEXT_RECOVERY
		) {
			lines = bank->recovery;
			lineCount = bank->recoveryCount;
		} else if (
			context == ZEQ_AI_DIALOGUE_CONTEXT_COMBAT
			&& (
				intent == ZEQ_AI_DIALOGUE_GENERIC
				|| intent == ZEQ_AI_DIALOGUE_CHALLENGE
				|| intent == ZEQ_AI_DIALOGUE_STATUS
			)
		) {
			lines = bank->combat;
			lineCount = bank->combatCount;
		} else if (
			context == ZEQ_AI_DIALOGUE_CONTEXT_INJURED
			&& (
				intent == ZEQ_AI_DIALOGUE_GENERIC
				|| intent == ZEQ_AI_DIALOGUE_STATUS
			)
		) {
			lines = bank->injured;
			lineCount = bank->injuredCount;
		}
	}

	return ZEQ_AI_DialogueChooseLine(
		clientNum,
		lines,
		lineCount,
		intent,
		context
	);
}

static const char *ZEQ_AI_DialogueEventName(
	zeqAIDialogueEvent_t event
) {
	switch ( event ) {
		case ZEQ_AI_DIALOGUE_EVENT_TRANSFORMED:
			return "transformed";

		case ZEQ_AI_DIALOGUE_EVENT_RIVAL_TRANSFORMED:
			return "rival_transformed";

		case ZEQ_AI_DIALOGUE_EVENT_VICTORY:
			return "victory";

		case ZEQ_AI_DIALOGUE_EVENT_RECOVERY:
			return "recovery";

		case ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_START:
			return "combat_struggle_start";

		case ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_END:
			return "combat_struggle_end";

		case ZEQ_AI_DIALOGUE_EVENT_CRITICAL:
			return "combat_critical";

		case ZEQ_AI_DIALOGUE_EVENT_ALLY_DOWN:
			return "combat_ally_down";

		case ZEQ_AI_DIALOGUE_EVENT_RIVAL_DOWN:
			return "combat_rival_down";

		case ZEQ_AI_DIALOGUE_EVENT_WITNESS_TRANSFORM:
			return "combat_witness_transform";

		case ZEQ_AI_DIALOGUE_EVENT_NONE:
		default:
			return "none";
	}
}


static const char *ZEQ_AI_DialogueObserverEventResponse(
	const zeqAIPersonality_t *personality,
	zeqAIDialogueEvent_t event,
	zeqAIDialogueLanguage_t language,
	qboolean isReply
) {
	const char *id;

	id = personality ? personality->id : "default";
	if (language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE)
		return zeqAIPortugueseObserver[event == ZEQ_AI_DIALOGUE_EVENT_ALLY_DOWN ? 0
			: event == ZEQ_AI_DIALOGUE_EVENT_RIVAL_DOWN ? 1 : isReply ? 2 : 3][ZEQ_AI_PortugueseProfile(id)];

	if ( language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH ) {
		if ( event == ZEQ_AI_DIALOGUE_EVENT_ALLY_DOWN ) {
			if ( !Q_stricmp( id, "goku" ) ) return "No! Hold on, I am coming!";
			if ( !Q_stricmp( id, "vegeta" ) ) return "Get up. This battle is not over.";
			if ( !Q_stricmp( id, "piccolo" ) ) return "An ally is down. Tighten the formation!";
			if ( !Q_stricmp( id, "freezer" ) ) return "Useless. I expected very little anyway.";
			return "An ally has fallen. Stay alert!";
		}

		if ( event == ZEQ_AI_DIALOGUE_EVENT_RIVAL_DOWN ) {
			if ( !Q_stricmp( id, "goku" ) ) return "That was a good fight. Get some rest.";
			if ( !Q_stricmp( id, "vegeta" ) ) return "One less. Who is next?";
			if ( !Q_stricmp( id, "piccolo" ) ) return "Target neutralized. Keep your guard up.";
			if ( !Q_stricmp( id, "freezer" ) ) return "How disappointing.";
			return "That opponent is down. The fight continues.";
		}

		if ( isReply ) {
			if ( !Q_stricmp( id, "goku" ) ) return "I am only getting started!";
			if ( !Q_stricmp( id, "vegeta" ) ) return "Now you understand the difference.";
			if ( !Q_stricmp( id, "piccolo" ) ) return "Do not waste time talking.";
			if ( !Q_stricmp( id, "freezer" ) ) return "Behold my true power.";
			return "This is the power I was holding back.";
		}

		if ( !Q_stricmp( id, "goku" ) ) return "Wow! That energy rose all at once!";
		if ( !Q_stricmp( id, "vegeta" ) ) return "Hmph. A transformation will not be enough.";
		if ( !Q_stricmp( id, "piccolo" ) ) return "That energy changed. Adjust the strategy.";
		if ( !Q_stricmp( id, "freezer" ) ) return "Another flashy trick.";
		return "That fighter just transformed. Stay ready.";
	}

	if ( event == ZEQ_AI_DIALOGUE_EVENT_ALLY_DOWN ) {
		if ( !Q_stricmp( id, "goku" ) ) return "No! Aguanta, ya voy!";
		if ( !Q_stricmp( id, "vegeta" ) ) return "Levantate. Esta batalla aun no termina.";
		if ( !Q_stricmp( id, "piccolo" ) ) return "Un aliado ha caido. Cierren la formacion!";
		if ( !Q_stricmp( id, "freezer" ) ) return "Inutil. Tampoco esperaba demasiado.";
		return "Un aliado ha caido. Mantenganse alerta!";
	}

	if ( event == ZEQ_AI_DIALOGUE_EVENT_RIVAL_DOWN ) {
		if ( !Q_stricmp( id, "goku" ) ) return "Fue una buena pelea. Descansa un poco.";
		if ( !Q_stricmp( id, "vegeta" ) ) return "Uno menos. Quien sigue?";
		if ( !Q_stricmp( id, "piccolo" ) ) return "Objetivo neutralizado. No bajen la guardia.";
		if ( !Q_stricmp( id, "freezer" ) ) return "Que decepcionante.";
		return "Ese rival ha caido. La pelea continua.";
	}

	if ( isReply ) {
		if ( !Q_stricmp( id, "goku" ) ) return "Apenas estoy comenzando!";
		if ( !Q_stricmp( id, "vegeta" ) ) return "Ahora entiendes la diferencia.";
		if ( !Q_stricmp( id, "piccolo" ) ) return "No pierdas tiempo hablando.";
		if ( !Q_stricmp( id, "freezer" ) ) return "Contempla mi verdadero poder.";
		return "Este es el poder que estaba conteniendo.";
	}

	if ( !Q_stricmp( id, "goku" ) ) return "Vaya! Su Ki subio de golpe!";
	if ( !Q_stricmp( id, "vegeta" ) ) return "Hmph. Una transformacion no sera suficiente.";
	if ( !Q_stricmp( id, "piccolo" ) ) return "Su energia cambio. Ajusten la estrategia.";
	if ( !Q_stricmp( id, "freezer" ) ) return "Otro truco vistoso.";
	return "Ese luchador se transformo. Mantenganse preparados.";
}


static const char *ZEQ_AI_DialogueCombatEventResponse(
	const zeqAIPersonality_t *personality,
	zeqAIDialogueEvent_t event,
	zeqAIDialogueLanguage_t language,
	qboolean isReply
) {
	const char *id;

	id = personality ? personality->id : "default";
	if (language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE)
		return zeqAIPortugueseCombat[event == ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_START ? (isReply ? 0 : 1)
			: event == ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_END ? 2 : 3][ZEQ_AI_PortugueseProfile(id)];

	if ( language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH ) {
		if ( event == ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_START ) {
			if ( isReply ) {
				if ( !Q_stricmp( id, "goku" ) ) return "That is it! Let us see who can hold out longer!";
				if ( !Q_stricmp( id, "vegeta" ) ) return "I am the one who will push you back!";
				if ( !Q_stricmp( id, "piccolo" ) ) return "Do not lose your concentration.";
				if ( !Q_stricmp( id, "freezer" ) ) return "What a pointless effort.";
				return "I will not give you any ground!";
			}

			if ( !Q_stricmp( id, "goku" ) ) return "Now we are talking! Push with everything you have!";
			if ( !Q_stricmp( id, "vegeta" ) ) return "I will not yield a single step!";
			if ( !Q_stricmp( id, "piccolo" ) ) return "Focus all your energy at one point!";
			if ( !Q_stricmp( id, "freezer" ) ) return "Do you really think you can surpass my power?";
			return "I will not give in!";
		}

		if ( event == ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_END ) {
			if ( !Q_stricmp( id, "goku" ) ) return "That was close... and incredible!";
			if ( !Q_stricmp( id, "vegeta" ) ) return "Hmph. Next time I will finish it sooner.";
			if ( !Q_stricmp( id, "piccolo" ) ) return "I need to refine my energy control.";
			if ( !Q_stricmp( id, "freezer" ) ) return "An insignificant distraction.";
			return "That clash took more energy than I expected.";
		}

		if ( !Q_stricmp( id, "goku" ) ) return "I can still fight... I will not give up!";
		if ( !Q_stricmp( id, "vegeta" ) ) return "Do not underestimate me because of a few wounds!";
		if ( !Q_stricmp( id, "piccolo" ) ) return "I must finish this before losing more energy.";
		if ( !Q_stricmp( id, "freezer" ) ) return "You will regret pushing me this far.";
		return "I am hurt, but this fight is not over.";
	}

	if ( event == ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_START ) {
		if ( isReply ) {
			if ( !Q_stricmp( id, "goku" ) ) return "Eso es! Veamos quien aguanta mas!";
			if ( !Q_stricmp( id, "vegeta" ) ) return "Yo soy quien te hara retroceder!";
			if ( !Q_stricmp( id, "piccolo" ) ) return "No pierdas la concentracion.";
			if ( !Q_stricmp( id, "freezer" ) ) return "Que esfuerzo tan inutil.";
			return "No te cedere terreno!";
		}

		if ( !Q_stricmp( id, "goku" ) ) return "Ahora si! Empuja con todo lo que tengas!";
		if ( !Q_stricmp( id, "vegeta" ) ) return "No cedere ni un solo paso!";
		if ( !Q_stricmp( id, "piccolo" ) ) return "Concentra toda la energia en un punto!";
		if ( !Q_stricmp( id, "freezer" ) ) return "De verdad crees que puedes superar mi poder?";
		return "No voy a ceder!";
	}

	if ( event == ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_END ) {
		if ( !Q_stricmp( id, "goku" ) ) return "Eso estuvo cerca... y fue increible!";
		if ( !Q_stricmp( id, "vegeta" ) ) return "Hmph. La proxima vez terminare antes.";
		if ( !Q_stricmp( id, "piccolo" ) ) return "Debo mejorar mi control de energia.";
		if ( !Q_stricmp( id, "freezer" ) ) return "Una distraccion sin importancia.";
		return "Ese choque gasto mas energia de la esperada.";
	}

	if ( !Q_stricmp( id, "goku" ) ) return "Todavia puedo pelear... no me rendire!";
	if ( !Q_stricmp( id, "vegeta" ) ) return "No me subestimes por unas heridas!";
	if ( !Q_stricmp( id, "piccolo" ) ) return "Debo terminar esto antes de perder mas energia.";
	if ( !Q_stricmp( id, "freezer" ) ) return "Te arrepentiras de haberme llevado hasta aqui.";
	return "Estoy herido, pero esta pelea no ha terminado.";
}


static const char *ZEQ_AI_DialogueEventResponse(
	int clientNum,
	const zeqAIPersonality_t *personality,
	zeqAIDialogueEvent_t event,
	zeqAIDialogueLanguage_t language
) {
	zeqAIDialogueEventBank_t *bank;
	const char **lines;
	int lineCount;

	if (
		event == ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_START
		|| event == ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_END
		|| event == ZEQ_AI_DIALOGUE_EVENT_CRITICAL
	) {
		return ZEQ_AI_DialogueCombatEventResponse(
			personality,
			event,
			language,
			qfalse
		);
	}

	if (
		event == ZEQ_AI_DIALOGUE_EVENT_ALLY_DOWN
		|| event == ZEQ_AI_DIALOGUE_EVENT_RIVAL_DOWN
		|| event == ZEQ_AI_DIALOGUE_EVENT_WITNESS_TRANSFORM
	) {
		return ZEQ_AI_DialogueObserverEventResponse(
			personality,
			event,
			language,
			qfalse
		);
	}

	bank = ZEQ_AI_DialogueGetEventBank(
		personality,
		language
	);

	lines = bank->victory;
	lineCount = bank->victoryCount;

	switch ( event ) {
		case ZEQ_AI_DIALOGUE_EVENT_TRANSFORMED:
			lines = bank->transformed;
			lineCount = bank->transformedCount;
			break;

		case ZEQ_AI_DIALOGUE_EVENT_RIVAL_TRANSFORMED:
			lines = bank->rivalTransformed;
			lineCount = bank->rivalTransformedCount;
			break;

		case ZEQ_AI_DIALOGUE_EVENT_RECOVERY:
			lines = bank->recovery;
			lineCount = bank->recoveryCount;
			break;

		case ZEQ_AI_DIALOGUE_EVENT_VICTORY:
		case ZEQ_AI_DIALOGUE_EVENT_NONE:
		default:
			break;
	}

	return ZEQ_AI_DialogueChooseLine(
		clientNum,
		lines,
		lineCount,
		(zeqAIDialogueIntent_t)event,
		ZEQ_AI_DIALOGUE_CONTEXT_NORMAL
	);
}

static qboolean ZEQ_AI_DialogueEntityAlive(
	const gentity_t *entity
);

static void ZEQ_AI_DialogueSanitizeMemoryKey(
	const char *source,
	char *output,
	int outputSize
) {
	int i;

	if ( !output || outputSize <= 0 ) {
		return;
	}

	output[0] = '\0';

	if ( !source || !source[0] ) {
		return;
	}

	Q_strncpyz(
		output,
		source,
		outputSize
	);

	Q_CleanStr( output );

	for ( i = 0; output[i]; i++ ) {
		if (
			output[i] == '|'
			|| output[i] == '\n'
			|| output[i] == '\r'
		) {
			output[i] = '_';
		}
	}
}


static int ZEQ_AI_DialogueParseMemoryInteger(
	const char *text
) {
	int result;
	int sign;

	if ( !text ) {
		return 0;
	}

	result = 0;
	sign = 1;

	if ( *text == '-' ) {
		sign = -1;
		text++;
	} else if ( *text == '+' ) {
		text++;
	}

	while ( *text >= '0' && *text <= '9' ) {
		result =
			result * 10
			+ ( *text - '0' );

		text++;
	}

	return result * sign;
}


static int ZEQ_AI_DialogueFindPersistentMemory(
	const char *profile,
	const char *player
) {
	int i;

	if (
		!profile
		|| !profile[0]
		|| !player
		|| !player[0]
	) {
		return -1;
	}

	for (
		i = 0;
		i < ZEQ_AI_SOCIAL_MEMORY_MAX_RECORDS;
		i++
	) {
		if (
			zeqAIPersistentSocialMemory[i].inUse
			&& !Q_stricmp(
				zeqAIPersistentSocialMemory[i].profile,
				profile
			)
			&& !Q_stricmp(
				zeqAIPersistentSocialMemory[i].player,
				player
			)
		) {
			return i;
		}
	}

	return -1;
}


static int ZEQ_AI_DialogueAllocatePersistentMemory(
	void
) {
	int i;
	int weakestIndex;
	int weakestInteractions;

	weakestIndex = 0;
	weakestInteractions =
		zeqAIPersistentSocialMemory[0].interactions;

	for (
		i = 0;
		i < ZEQ_AI_SOCIAL_MEMORY_MAX_RECORDS;
		i++
	) {
		if ( !zeqAIPersistentSocialMemory[i].inUse ) {
			return i;
		}

		if (
			zeqAIPersistentSocialMemory[i].interactions
			< weakestInteractions
		) {
			weakestIndex = i;
			weakestInteractions =
				zeqAIPersistentSocialMemory[i].interactions;
		}
	}

	/*
	 * Si se alcanzan 256 identidades, sustituir la memoria con
	 * menos interacciones en vez de impedir nuevos recuerdos.
	 */
	return weakestIndex;
}


static void ZEQ_AI_DialogueLoadPersistentMemory(
	void
) {
	char *cursor;
	char *line;
	char *separator;
	char *profile;
	char *player;
	char *scoreText;
	char *interactionsText;
	fileHandle_t file;
	int fileLength;
	int recordCount;
	int recordIndex;

	if ( zeqAIPersistentSocialMemoryLoaded ) {
		return;
	}

	zeqAIPersistentSocialMemoryLoaded = qtrue;

	memset(
		zeqAIPersistentSocialMemory,
		0,
		sizeof( zeqAIPersistentSocialMemory )
	);

	file = 0;
	fileLength =
		trap_FS_FOpenFile(
			ZEQ_AI_SOCIAL_MEMORY_FILE,
			&file,
			FS_READ
		);

	if ( fileLength <= 0 || !file ) {
		if ( file ) {
			trap_FS_FCloseFile( file );
		}

		G_Printf(
			"ZEQ AI MEMORY: no existe memoria persistente; se creara al conversar\n"
		);
		return;
	}

	if (
		fileLength
		>= ZEQ_AI_SOCIAL_MEMORY_FILE_SIZE
	) {
		fileLength =
			ZEQ_AI_SOCIAL_MEMORY_FILE_SIZE - 1;
	}

	trap_FS_Read(
		zeqAIPersistentSocialMemoryFileBuffer,
		fileLength,
		file
	);

	zeqAIPersistentSocialMemoryFileBuffer[
		fileLength
	] = '\0';

	trap_FS_FCloseFile( file );

	cursor =
		zeqAIPersistentSocialMemoryFileBuffer;

	recordCount = 0;

	while ( cursor && *cursor ) {
		line = cursor;

		while (
			*cursor
			&& *cursor != '\n'
			&& *cursor != '\r'
		) {
			cursor++;
		}

		if ( *cursor ) {
			*cursor = '\0';
			cursor++;

			while (
				*cursor == '\n'
				|| *cursor == '\r'
			) {
				cursor++;
			}
		}

		if (
			!line[0]
			|| !Q_stricmp(
				line,
				ZEQ_AI_SOCIAL_MEMORY_VERSION
			)
		) {
			continue;
		}

		profile = line;
		separator = strchr( profile, '|' );

		if ( !separator ) {
			continue;
		}

		*separator = '\0';
		player = separator + 1;
		separator = strchr( player, '|' );

		if ( !separator ) {
			continue;
		}

		*separator = '\0';
		scoreText = separator + 1;
		separator = strchr( scoreText, '|' );

		if ( !separator ) {
			continue;
		}

		*separator = '\0';
		interactionsText = separator + 1;

		if ( !profile[0] || !player[0] ) {
			continue;
		}

		recordIndex =
			ZEQ_AI_DialogueAllocatePersistentMemory();

		memset(
			&zeqAIPersistentSocialMemory[recordIndex],
			0,
			sizeof(
				zeqAIPersistentSocialMemory[recordIndex]
			)
		);

		zeqAIPersistentSocialMemory[
			recordIndex
		].inUse = qtrue;

		Q_strncpyz(
			zeqAIPersistentSocialMemory[
				recordIndex
			].profile,
			profile,
			sizeof(
				zeqAIPersistentSocialMemory[
					recordIndex
				].profile
			)
		);

		Q_strncpyz(
			zeqAIPersistentSocialMemory[
				recordIndex
			].player,
			player,
			sizeof(
				zeqAIPersistentSocialMemory[
					recordIndex
				].player
			)
		);

		zeqAIPersistentSocialMemory[
			recordIndex
		].score =
			ZEQ_AI_DialogueParseMemoryInteger(
				scoreText
			);

		if (
			zeqAIPersistentSocialMemory[
				recordIndex
			].score > 100
		) {
			zeqAIPersistentSocialMemory[
				recordIndex
			].score = 100;
		} else if (
			zeqAIPersistentSocialMemory[
				recordIndex
			].score < -100
		) {
			zeqAIPersistentSocialMemory[
				recordIndex
			].score = -100;
		}

		zeqAIPersistentSocialMemory[
			recordIndex
		].interactions =
			ZEQ_AI_DialogueParseMemoryInteger(
				interactionsText
			);

		if (
			zeqAIPersistentSocialMemory[
				recordIndex
			].interactions < 0
		) {
			zeqAIPersistentSocialMemory[
				recordIndex
			].interactions = 0;
		}

		recordCount++;
	}

	G_Printf(
		"ZEQ AI MEMORY: se restauraron %d recuerdos persistentes\n",
		recordCount
	);
}


static void ZEQ_AI_DialogueSavePersistentMemory(
	void
) {
	char line[256];
	fileHandle_t file;
	int i;
	int lineLength;

	file = 0;

	trap_FS_FOpenFile(
		ZEQ_AI_SOCIAL_MEMORY_FILE,
		&file,
		FS_WRITE
	);

	if ( !file ) {
		ZEQ_AI_ImportantPrintf(
			"ZEQ AI MEMORY WARNING: no se pudo guardar %s\n",
			ZEQ_AI_SOCIAL_MEMORY_FILE
		);
		return;
	}

	Com_sprintf(
		line,
		sizeof( line ),
		"%s\n",
		ZEQ_AI_SOCIAL_MEMORY_VERSION
	);

	trap_FS_Write(
		line,
		strlen( line ),
		file
	);

	for (
		i = 0;
		i < ZEQ_AI_SOCIAL_MEMORY_MAX_RECORDS;
		i++
	) {
		if (
			!zeqAIPersistentSocialMemory[i].inUse
		) {
			continue;
		}

		Com_sprintf(
			line,
			sizeof( line ),
			"%s|%s|%d|%d\n",
			zeqAIPersistentSocialMemory[i].profile,
			zeqAIPersistentSocialMemory[i].player,
			zeqAIPersistentSocialMemory[i].score,
			zeqAIPersistentSocialMemory[
				i
			].interactions
		);

		lineLength = strlen( line );

		trap_FS_Write(
			line,
			lineLength,
			file
		);
	}

	trap_FS_FCloseFile( file );
}


static qboolean ascLanguageSessionKnown[MAX_CLIENTS];
static qboolean ascLanguageSessionSeen[MAX_CLIENTS];
static int ascLanguageSessionEnter[MAX_CLIENTS];
static char ascLanguageSessionChoice[MAX_CLIENTS][8];
static zeqAIDialogueLanguage_t ascLanguageSessionValue[MAX_CLIENTS];

/* Per human, not per bot/server. Explicit initial preferences take precedence
 * over old persistent memory, until this session's conversation adapts them. */
static qboolean ZEQ_AI_DialogueSettingsLanguage(
	const gentity_t *player, zeqAIDialogueLanguage_t *language
) {
	char userinfo[MAX_INFO_STRING], choice[8];
	int index;
	if (!player || !player->client || !language) return qfalse;
	index = (int)(player-g_entities);
	if ( index < 0 || index >= MAX_CLIENTS ) return qfalse;
	trap_GetUserinfo(index,userinfo,sizeof(userinfo));
	Q_strncpyz(choice,Info_ValueForKey(userinfo,"cl_botLanguage"),sizeof(choice));
	if ( !ascLanguageSessionSeen[index]
		|| ascLanguageSessionEnter[index] != player->client->pers.enterTime
		|| Q_stricmp(choice,ascLanguageSessionChoice[index]) ) {
		ascLanguageSessionSeen[index] = qtrue;
		ascLanguageSessionEnter[index] = player->client->pers.enterTime;
		Q_strncpyz(ascLanguageSessionChoice[index],choice,sizeof(ascLanguageSessionChoice[index]));
		ascLanguageSessionKnown[index] = qfalse;
	}
	if ( Q_stricmp(choice,"en") && Q_stricmp(choice,"es") && Q_stricmp(choice,"pt") ) return qfalse;
	if ( ascLanguageSessionKnown[index] ) *language = ascLanguageSessionValue[index];
	else *language = !Q_stricmp(choice,"en") ? ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH
		: !Q_stricmp(choice,"pt") ? ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE : ZEQ_AI_DIALOGUE_LANGUAGE_SPANISH;
	return qtrue;
}

static qboolean ZEQ_AI_DialogueGetPlayerLanguage(
	const gentity_t *player,
	zeqAIDialogueLanguage_t *language
) {
	char cleanName[MAX_NETNAME];
	int recordIndex;

	if (
		!player
		|| !player->client
		|| !language
		|| ( player->r.svFlags & SVF_BOT )
	) {
		return qfalse;
	}

	if ( ZEQ_AI_DialogueSettingsLanguage(player,language) ) return qtrue;
	ZEQ_AI_DialogueLoadPersistentMemory();

	ZEQ_AI_DialogueSanitizeMemoryKey(
		player->client->pers.netname,
		cleanName,
		sizeof( cleanName )
	);

	if ( !cleanName[0] ) {
		return qfalse;
	}

	recordIndex =
		ZEQ_AI_DialogueFindPersistentMemory(
			ZEQ_AI_LANGUAGE_MEMORY_PROFILE,
			cleanName
		);

	if (
		recordIndex < 0
		|| zeqAIPersistentSocialMemory[
			recordIndex
		].score < (int)ZEQ_AI_DIALOGUE_LANGUAGE_SPANISH
		|| zeqAIPersistentSocialMemory[
			recordIndex
		].score > (int)ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE
	) {
		return qfalse;
	}

	*language =
		(zeqAIDialogueLanguage_t)
			zeqAIPersistentSocialMemory[
				recordIndex
			].score;

	return qtrue;
}


static void ZEQ_AI_DialogueStorePlayerLanguage(
	gentity_t *player,
	zeqAIDialogueLanguage_t language
) {
	char cleanName[MAX_NETNAME];
	int i;
	int recordIndex;
	qboolean changed;
	zeqAIDialogueLanguage_t initialLanguage;
	int sessionIndex;

	if (
		!player
		|| !player->client
		|| ( player->r.svFlags & SVF_BOT )
	) {
		return;
	}

	ZEQ_AI_DialogueSettingsLanguage(player,&initialLanguage);
	sessionIndex = (int)(player-g_entities);
	if ( sessionIndex >= 0 && sessionIndex < MAX_CLIENTS ) {
		ascLanguageSessionKnown[sessionIndex] = qtrue;
		ascLanguageSessionValue[sessionIndex] = language;
	}
	ZEQ_AI_DialogueLoadPersistentMemory();

	ZEQ_AI_DialogueSanitizeMemoryKey(
		player->client->pers.netname,
		cleanName,
		sizeof( cleanName )
	);

	if ( !cleanName[0] ) {
		return;
	}

	recordIndex =
		ZEQ_AI_DialogueFindPersistentMemory(
			ZEQ_AI_LANGUAGE_MEMORY_PROFILE,
			cleanName
		);

	changed = qfalse;

	if ( recordIndex < 0 ) {
		recordIndex =
			ZEQ_AI_DialogueAllocatePersistentMemory();

		memset(
			&zeqAIPersistentSocialMemory[recordIndex],
			0,
			sizeof(
				zeqAIPersistentSocialMemory[recordIndex]
			)
		);

		zeqAIPersistentSocialMemory[
			recordIndex
		].inUse = qtrue;

		Q_strncpyz(
			zeqAIPersistentSocialMemory[
				recordIndex
			].profile,
			ZEQ_AI_LANGUAGE_MEMORY_PROFILE,
			sizeof(
				zeqAIPersistentSocialMemory[
					recordIndex
				].profile
			)
		);

		Q_strncpyz(
			zeqAIPersistentSocialMemory[
				recordIndex
			].player,
			cleanName,
			sizeof(
				zeqAIPersistentSocialMemory[
					recordIndex
				].player
			)
		);

		changed = qtrue;
	} else if (
		zeqAIPersistentSocialMemory[
			recordIndex
		].score != (int)language
	) {
		changed = qtrue;
	}

	zeqAIPersistentSocialMemory[
		recordIndex
	].score = (int)language;

	/*
	 * Proteger este registro frente al reemplazo por límite de
	 * memoria. No representa un número real de conversaciones.
	 */
	zeqAIPersistentSocialMemory[
		recordIndex
	].interactions =
		ZEQ_AI_LANGUAGE_MEMORY_PRIORITY;

	if ( !changed ) {
		return;
	}

	ZEQ_AI_DialogueSavePersistentMemory();

	/*
	 * En una partida local, todos los bots oyen al mismo jugador
	 * principal y pueden adoptar inmediatamente el cambio.
	 *
	 * En servidores dedicados no se hace esta propagación global:
	 * cada bot resolverá el idioma del humano al que se dirige.
	 */
	if ( player->client->pers.localClient ) {
		for ( i = 0; i < level.maxclients; i++ ) {
			if (
				g_entities[i].inuse
				&& g_entities[i].client
				&& (
					g_entities[i].r.svFlags
					& SVF_BOT
				)
			) {
				zeqAIDialoguePreferredLanguage[i] =
					language;

				zeqAIDialogueLanguageInitialized[i] =
					qtrue;
			}
		}
	}

	G_Printf(
		"ZEQ AI LANGUAGE: jugador '%s' prefiere %s; memoria guardada\n",
		cleanName,
		ZEQ_AI_DialogueLanguageName( language )
	);
}


static zeqAIDialogueLanguage_t
ZEQ_AI_DialogueFindInitialLanguage(void) {
	gentity_t *candidate;
	zeqAIDialogueLanguage_t language;
	int i;
	int pass;

	language = ZEQ_AI_DIALOGUE_LANGUAGE_SPANISH;

	/*
	 * Primero buscar al jugador local; en un servidor dedicado,
	 * usar cualquier humano conectado que tenga una preferencia.
	 */
	for ( pass = 0; pass < 2; pass++ ) {
		for ( i = 0; i < level.maxclients; i++ ) {
			candidate = &g_entities[i];

			if (
				!candidate->inuse
				|| !candidate->client
				|| candidate->client->pers.connected
						== CON_DISCONNECTED
				|| ( candidate->r.svFlags & SVF_BOT )
				|| (
					pass == 0
					&& !candidate->client->pers.localClient
				)
			) {
				continue;
			}

			if (
				ZEQ_AI_DialogueGetPlayerLanguage(
					candidate,
					&language
				)
			) {
				return language;
			}
		}
	}

	return language;
}


/* All bots consult the same connected humans for their initial language.
 * Resolve it once per server tick, keeping per-bot conversations separate. */
static zeqAIDialogueLanguage_t ZEQ_AI_DialogueInitialLanguageForBot(gentity_t *bot) {
 static int lastFrame=-1;
 static zeqAIDialogueLanguage_t language;
 (void)bot;
 if(lastFrame!=level.framenum) {
  language=ZEQ_AI_DialogueFindInitialLanguage();
  lastFrame=level.framenum;
 }
 return language;
}

/* Bots may spawn before the human finishes connecting. Until their first
 * spoken line, recheck the player's preference and discard stale startup text. */
static void ZEQ_AI_DialogueRefreshInitialLanguage(gentity_t *bot) {
	int clientNum;
	zeqAIDialogueLanguage_t language;
	clientNum = ZEQ_AI_DialogueClientIndex(bot);
	if (clientNum < 0 || zeqAIDialogueLastText[clientNum][0]) return;
	language = ZEQ_AI_DialogueInitialLanguageForBot(bot);
	if (language == zeqAIDialoguePreferredLanguage[clientNum]) return;
	zeqAIDialoguePreferredLanguage[clientNum] = language;
	zeqAIDialoguePendingText[clientNum][0] = 0;
	zeqAIDialoguePendingEvent[clientNum][0] = 0;
	zeqAIDialogueSpeakTime[clientNum] = 0;
	zeqAIDialogueCooldownUntil[clientNum] = 0;
	zeqAIDialoguePendingReplyTarget[clientNum] = -1;
	zeqAIDialogueExternalRequestId[clientNum] = 0;
}

static void ZEQ_AI_DialogueGetMemoryProfile(
	const zeqAIPersonality_t *personality,
	char *output,
	int outputSize
) {
	const char *profile;

	profile = "default";

	if (
		personality
		&& personality->id
		&& personality->id[0]
	) {
		profile = personality->id;
	}

	ZEQ_AI_DialogueSanitizeMemoryKey(
		profile,
		output,
		outputSize
	);

	if ( !output[0] ) {
		Q_strncpyz(
			output,
			"default",
			outputSize
		);
	}
}


static void ZEQ_AI_DialogueEnsureIdentity(
	gentity_t *player
) {
	char cleanName[MAX_NETNAME];
	int botNum;
	int playerNum;

	playerNum =
		ZEQ_AI_DialogueClientIndex( player );

	if (
		playerNum < 0
		|| !player
		|| !player->client
	) {
		return;
	}

	Q_strncpyz(
		cleanName,
		player->client->pers.netname,
		sizeof( cleanName )
	);

	Q_CleanStr( cleanName );

	if (
		!Q_stricmp(
			zeqAIDialogueRememberedClientName[
				playerNum
			],
			cleanName
		)
	) {
		return;
	}

	/*
	 * El slot pertenece a otra identidad. Limpiar solamente
	 * los recuerdos relacionados con ese numero de cliente.
	 */
	for ( botNum = 0; botNum < MAX_CLIENTS; botNum++ ) {
		zeqAIDialogueRelationship[botNum][playerNum] =
			0;

		zeqAIDialogueInteractionCount[
			botNum
		][playerNum] = 0;

		zeqAIDialogueRelationshipLoaded[
			botNum
		][playerNum] = qfalse;
	}

	Q_strncpyz(
		zeqAIDialogueRememberedClientName[playerNum],
		cleanName,
		sizeof(
			zeqAIDialogueRememberedClientName[
				playerNum
			]
		)
	);
}


static void ZEQ_AI_DialogueEnsurePersistentPair(
	int botNum,
	gentity_t *player,
	const zeqAIPersonality_t *personality
) {
	char profile[MAX_QPATH];
	int i;
	int playerNum;
	int recordIndex;

	playerNum =
		ZEQ_AI_DialogueClientIndex( player );

	if (
		botNum < 0
		|| botNum >= MAX_CLIENTS
		|| playerNum < 0
	) {
		return;
	}

	ZEQ_AI_DialogueLoadPersistentMemory();
	ZEQ_AI_DialogueEnsureIdentity( player );

	ZEQ_AI_DialogueGetMemoryProfile(
		personality,
		profile,
		sizeof( profile )
	);

	if (
		Q_stricmp(
			zeqAIDialogueRememberedBotProfile[
				botNum
			],
			profile
		)
	) {
		for ( i = 0; i < MAX_CLIENTS; i++ ) {
			zeqAIDialogueRelationship[botNum][i] =
				0;

			zeqAIDialogueInteractionCount[botNum][i] =
				0;

			zeqAIDialogueRelationshipLoaded[botNum][i] =
				qfalse;
		}

		Q_strncpyz(
			zeqAIDialogueRememberedBotProfile[
				botNum
			],
			profile,
			sizeof(
				zeqAIDialogueRememberedBotProfile[
					botNum
				]
			)
		);
	}

	if (
		zeqAIDialogueRelationshipLoaded[
			botNum
		][playerNum]
	) {
		return;
	}

	recordIndex =
		ZEQ_AI_DialogueFindPersistentMemory(
			profile,
			zeqAIDialogueRememberedClientName[
				playerNum
			]
		);

	if ( recordIndex >= 0 ) {
		zeqAIDialogueRelationship[
			botNum
		][playerNum] =
			zeqAIPersistentSocialMemory[
				recordIndex
			].score;

		zeqAIDialogueInteractionCount[
			botNum
		][playerNum] =
			zeqAIPersistentSocialMemory[
				recordIndex
			].interactions;
	}

	zeqAIDialogueRelationshipLoaded[
		botNum
	][playerNum] = qtrue;
}


int ZEQ_AI_DialogueRelationshipScore(
	gentity_t *bot,
	gentity_t *player
) {
	const zeqAIPersonality_t *personality;
	int botNum;
	int playerNum;

	/* Battle Royale ignores stored friendships without deleting them. */
	if ( g_ascendantBattleRoyale.integer ) {
		return 0;
	}

	botNum =
		ZEQ_AI_DialogueClientIndex( bot );

	playerNum =
		ZEQ_AI_DialogueClientIndex( player );

	if (
		botNum < 0
		|| playerNum < 0
		|| !bot
		|| !bot->client
		|| !player
		|| !player->client
	) {
		return 0;
	}

	personality =
		ZEQ_AI_PersonalityGet( bot );

	ZEQ_AI_DialogueEnsurePersistentPair(
		botNum,
		player,
		personality
	);

	return
		zeqAIDialogueRelationship[
			botNum
		][playerNum];
}


static void ZEQ_AI_DialogueStorePersistentPair(
	int botNum,
	int playerNum,
	const zeqAIPersonality_t *personality
) {
	char profile[MAX_QPATH];
	char player[MAX_NETNAME];
	int recordIndex;

	if (
		botNum < 0
		|| botNum >= MAX_CLIENTS
		|| playerNum < 0
		|| playerNum >= MAX_CLIENTS
	) {
		return;
	}

	ZEQ_AI_DialogueGetMemoryProfile(
		personality,
		profile,
		sizeof( profile )
	);

	ZEQ_AI_DialogueSanitizeMemoryKey(
		zeqAIDialogueRememberedClientName[playerNum],
		player,
		sizeof( player )
	);

	if ( !player[0] ) {
		return;
	}

	recordIndex =
		ZEQ_AI_DialogueFindPersistentMemory(
			profile,
			player
		);

	if ( recordIndex < 0 ) {
		recordIndex =
			ZEQ_AI_DialogueAllocatePersistentMemory();

		memset(
			&zeqAIPersistentSocialMemory[recordIndex],
			0,
			sizeof(
				zeqAIPersistentSocialMemory[recordIndex]
			)
		);

		zeqAIPersistentSocialMemory[
			recordIndex
		].inUse = qtrue;

		Q_strncpyz(
			zeqAIPersistentSocialMemory[
				recordIndex
			].profile,
			profile,
			sizeof(
				zeqAIPersistentSocialMemory[
					recordIndex
				].profile
			)
		);

		Q_strncpyz(
			zeqAIPersistentSocialMemory[
				recordIndex
			].player,
			player,
			sizeof(
				zeqAIPersistentSocialMemory[
					recordIndex
				].player
			)
		);
	}

	zeqAIPersistentSocialMemory[
		recordIndex
	].score =
		zeqAIDialogueRelationship[
			botNum
		][playerNum];

	zeqAIPersistentSocialMemory[
		recordIndex
	].interactions =
		zeqAIDialogueInteractionCount[
			botNum
		][playerNum];

	ZEQ_AI_DialogueSavePersistentMemory();
}


static int ZEQ_AI_DialogueUpdateRelationship(
	int botNum,
	gentity_t *player,
	zeqAIDialogueIntent_t intent,
	zeqAIDialogueOrder_t socialOrder,
	qboolean cancelOrder,
	const zeqAIPersonality_t *personality
) {
	int delta;
	int playerNum;
	int score;

	playerNum =
		ZEQ_AI_DialogueClientIndex( player );

	if (
		botNum < 0
		|| botNum >= MAX_CLIENTS
		|| playerNum < 0
	) {
		return 0;
	}

	ZEQ_AI_DialogueEnsurePersistentPair(
		botNum,
		player,
		personality
	);

	delta = 0;

	switch ( intent ) {
		case ZEQ_AI_DIALOGUE_GREETING:
			delta = 5;
			break;

		case ZEQ_AI_DIALOGUE_ACKNOWLEDGEMENT:
			delta = 8;
			break;

		case ZEQ_AI_DIALOGUE_CHALLENGE:
			delta = 2;

			if ( personality ) {
				delta +=
					(int)(
						personality->aggression
						* 4.0f
					);
			}
			break;

		case ZEQ_AI_DIALOGUE_INSULT:
			delta = -12;

			if ( personality ) {
				delta -=
					(int)(
						personality->pressure
						* 8.0f
					);
			}
			break;

		case ZEQ_AI_DIALOGUE_STATUS:
			delta = 1;
			break;

		case ZEQ_AI_DIALOGUE_MEMORY:
		case ZEQ_AI_DIALOGUE_GENERIC:
		default:
			break;
	}

	if ( socialOrder == ZEQ_AI_DIALOGUE_ORDER_FOLLOW ) {
		delta += 5;
	} else if (
		socialOrder == ZEQ_AI_DIALOGUE_ORDER_WAIT
	) {
		delta += 2;
	} else if (
		socialOrder == ZEQ_AI_DIALOGUE_ORDER_HELP
	) {
		delta += 4;
	} else if ( cancelOrder ) {
		delta += 1;
	}

	score =
		zeqAIDialogueRelationship[botNum][playerNum]
		+ delta;

	if ( score > 100 ) {
		score = 100;
	} else if ( score < -100 ) {
		score = -100;
	}

	zeqAIDialogueRelationship[botNum][playerNum] =
		score;

	zeqAIDialogueInteractionCount[botNum][playerNum]++;

	ZEQ_AI_DialogueStorePersistentPair(
		botNum,
		playerNum,
		personality
	);

	G_Printf(
		"ZEQ AI MEMORY: bot %d relacion con jugador %d = %d, interacciones %d\n",
		botNum,
		playerNum,
		score,
		zeqAIDialogueInteractionCount[
			botNum
		][playerNum]
	);

	return score;
}


static void ZEQ_AI_DialogueBuildMemoryResponse(
	int botNum,
	gentity_t *player,
	zeqAIDialogueLanguage_t language,
	char *output,
	int outputSize
) {
	char cleanName[MAX_NETNAME];
	int playerNum;
	int score;
	int interactions;

	if ( !output || outputSize <= 0 ) {
		return;
	}

	output[0] = '\0';

	playerNum =
		ZEQ_AI_DialogueClientIndex( player );

	if (
		botNum < 0
		|| botNum >= MAX_CLIENTS
		|| playerNum < 0
		|| !player
		|| !player->client
	) {
		Q_strncpyz(
			output,
			language
				== ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH
				? "I do not remember you yet."
				: language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE
					? "Ainda nao me lembro de voce."
					: "Todavia no te recuerdo.",
			outputSize
		);
		return;
	}

	Q_strncpyz(
		cleanName,
		player->client->pers.netname,
		sizeof( cleanName )
	);

	Q_CleanStr( cleanName );

	score =
		zeqAIDialogueRelationship[botNum][playerNum];

	interactions =
		zeqAIDialogueInteractionCount[
			botNum
		][playerNum];

	if ( language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE ) {
		Com_sprintf(output, outputSize,
			score >= 25 ? "Claro, %s. Considero voce um aliado de confianca."
			: score >= 8 ? "Lembro de voce, %s. Voce conquistou algum respeito."
			: score <= -25 ? "Nao esqueci voce, %s. Ainda temos contas a acertar."
			: score <= -8 ? "Lembro de voce, %s, mas nao com carinho."
			: interactions <= 1 ? "Nao muito bem, %s. Quase nao conversamos."
			: "Lembro de voce, %s. Ainda estou formando uma opiniao.", cleanName);
		return;
	}

	if ( language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH ) {
		if ( score >= 25 ) {
			Com_sprintf(
				output,
				outputSize,
				"Of course, %s. I consider you a trusted ally.",
				cleanName
			);
		} else if ( score >= 8 ) {
			Com_sprintf(
				output,
				outputSize,
				"I remember you, %s. You have earned some respect.",
				cleanName
			);
		} else if ( score <= -25 ) {
			Com_sprintf(
				output,
				outputSize,
				"I have not forgotten you, %s. We still have a score to settle.",
				cleanName
			);
		} else if ( score <= -8 ) {
			Com_sprintf(
				output,
				outputSize,
				"I remember you, %s, and not fondly.",
				cleanName
			);
		} else if ( interactions <= 1 ) {
			Com_sprintf(
				output,
				outputSize,
				"Not very well, %s. We have barely spoken.",
				cleanName
			);
		} else {
			Com_sprintf(
				output,
				outputSize,
				"I remember you, %s. I am still forming an opinion.",
				cleanName
			);
		}

		return;
	}

	if ( score >= 25 ) {
		Com_sprintf(
			output,
			outputSize,
			"Claro, %s. Te considero un aliado de confianza.",
			cleanName
		);
	} else if ( score >= 8 ) {
		Com_sprintf(
			output,
			outputSize,
			"Te recuerdo, %s. Te has ganado algo de respeto.",
			cleanName
		);
	} else if ( score <= -25 ) {
		Com_sprintf(
			output,
			outputSize,
			"No te he olvidado, %s. Aun tenemos cuentas pendientes.",
			cleanName
		);
	} else if ( score <= -8 ) {
		Com_sprintf(
			output,
			outputSize,
			"Te recuerdo, %s, y no con agrado.",
			cleanName
		);
	} else if ( interactions <= 1 ) {
		Com_sprintf(
			output,
			outputSize,
			"No demasiado, %s. Casi no hemos hablado.",
			cleanName
		);
	} else {
		Com_sprintf(
			output,
			outputSize,
			"Te recuerdo, %s. Todavia estoy formando una opinion.",
			cleanName
		);
	}
}


/*
 * Una peticion de ayuda funciona como una llamada de radio tactica.
 *
 * Normalmente responde un solo aliado. Si el solicitante esta en estado
 * critico pueden responder dos. Se prefieren bots libres y cercanos para
 * evitar que todo el equipo abandone simultaneamente sus propios duelos.
 */
static const char *ZEQ_AI_DialogueHelpAcknowledgement(
	const zeqAIPersonality_t *personality,
	zeqAIDialogueLanguage_t language
) {
	const char *id;

	id = personality ? personality->id : "default";
	if ( language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE ) {
		if (!Q_stricmp(id,"goku")) return "Estou indo! Aguente firme!";
		if (!Q_stricmp(id,"vegeta")) return "Nao se acostume. Estou a caminho.";
		if (!Q_stricmp(id,"piccolo")) return "Entendido. Vou cobrir sua posicao.";
		if (!Q_stricmp(id,"freezer")) return "Nao confunda minha intervencao com compaixao.";
		return "Entendido. Estou indo ajudar.";
	}

	if ( language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH ) {
		if ( !Q_stricmp( id, "goku" ) ) {
			return "I am coming! Hold on!";
		}
		if ( !Q_stricmp( id, "vegeta" ) ) {
			return "Do not get used to it. I am on my way.";
		}
		if ( !Q_stricmp( id, "piccolo" ) ) {
			return "Understood. I will cover your position.";
		}
		if ( !Q_stricmp( id, "freezer" ) ) {
			return "Do not mistake my intervention for compassion.";
		}
		return "Copy that. Moving to support you.";
	}

	if ( !Q_stricmp( id, "goku" ) ) {
		return "Voy para alla! Aguanta!";
	}
	if ( !Q_stricmp( id, "vegeta" ) ) {
		return "No te acostumbres. Ya voy.";
	}
	if ( !Q_stricmp( id, "piccolo" ) ) {
		return "Recibido. Cubrire tu posicion.";
	}
	if ( !Q_stricmp( id, "freezer" ) ) {
		return "No confundas mi intervencion con compasion.";
	}
	return "Entendido. Voy a darte apoyo.";
}


static int ZEQ_AI_DialogueIssueHelpOrder(
	gentity_t *speaker
) {
	gentity_t *candidate;
	gentity_t *selectedBot;
	gentity_t *selected[2];
	const zeqAIPersonality_t *responderPersonality;
	const char *acknowledgement;
	vec3_t difference;
	float distanceSquared;
	float bestDistanceSquared;
	int candidateNum;
	int speakerNum;
	int selectedNum;
	int selectedClientNum;
	int responder;
	int maximumResponders;
	int candidateEngaged;
	int bestEngaged;
	int count;
	int responseDelay;
	zeqAIDialogueLanguage_t language;

	if ( !speaker || !speaker->client ) {
		return 0;
	}

	speakerNum = (int)( speaker - g_entities );
	language = zeqAIDialoguePreferredLanguage[speakerNum];
	selected[0] = NULL;
	selected[1] = NULL;

	/*
	 * Con 20 por ciento de vida o menos la llamada es critica y admite
	 * un segundo refuerzo. En cualquier otro caso responde solo uno.
	 */
	maximumResponders = 1;

	if (
		speaker->client->ps.powerLevel[plMaximum] > 0
		&& speaker->client->ps.powerLevel[plHealth] * 100
			<= speaker->client->ps.powerLevel[plMaximum] * 20
	) {
		maximumResponders = 2;
	}

	count = 0;

	for ( responder = 0; responder < maximumResponders; responder++ ) {
		selectedNum = -1;
		bestEngaged = 2;
		bestDistanceSquared = 999999999.0f;

		for (
			candidateNum = 0;
			candidateNum < level.maxclients;
			candidateNum++
		) {
			candidate = &g_entities[candidateNum];

			if (
				candidate == speaker
				|| candidate == selected[0]
				|| candidate == selected[1]
				|| !( candidate->r.svFlags & SVF_BOT )
				|| !ZEQ_AI_DialogueEntityAlive( candidate )
				|| !ZEQ_AI_AreAllies( candidate, speaker )
			) {
				continue;
			}

			VectorSubtract(
				candidate->client->ps.origin,
				speaker->client->ps.origin,
				difference
			);

			distanceSquared = VectorLengthSquared( difference );
			candidateEngaged =
				candidate->client->ps.lockedTarget > 0 ? 1 : 0;

			if (
				candidateEngaged < bestEngaged
				|| (
					candidateEngaged == bestEngaged
					&& distanceSquared < bestDistanceSquared
				)
			) {
				selectedNum = candidateNum;
				bestEngaged = candidateEngaged;
				bestDistanceSquared = distanceSquared;
			}
		}

		if ( selectedNum < 0 ) {
			break;
		}

		selectedClientNum = selectedNum;
		selectedBot = &g_entities[selectedClientNum];
		selected[responder] = selectedBot;

		zeqAIDialogueRequestedTarget[selectedClientNum] = -1;
		zeqAIDialogueRequestedTargetUntil[selectedClientNum] = 0;
		zeqAIDialogueOrder[selectedClientNum] =
			ZEQ_AI_DIALOGUE_ORDER_HELP;
		zeqAIDialogueOrderIssuer[selectedClientNum] = speakerNum;
		zeqAIDialogueOrderUntil[selectedClientNum] =
			level.time + ZEQ_AI_DIALOGUE_HELP_DURATION;

		/* Una llamada tactica desplaza solamente charla ambiental. */
		if (
			zeqAIDialoguePendingText[selectedClientNum][0]
			&& !Q_stricmpn(
				zeqAIDialoguePendingEvent[selectedClientNum],
				"ambient_",
				8
			)
		) {
			zeqAIDialoguePendingText[selectedClientNum][0] = '\0';
			zeqAIDialoguePendingEvent[selectedClientNum][0] = '\0';
			zeqAIDialogueSpeakTime[selectedClientNum] = 0;
			zeqAIDialogueCooldownUntil[selectedClientNum] = 0;
			zeqAIDialoguePendingReplyTarget[selectedClientNum] = -1;
			zeqAIDialogueExternalRequestId[selectedClientNum] = 0;
		}

		if (
			!zeqAIDialoguePendingText[selectedClientNum][0]
			&& zeqAIDialogueCooldownUntil[selectedClientNum]
				<= level.time
		) {
			responderPersonality =
				ZEQ_AI_PersonalityGet( selectedBot );
			acknowledgement =
				ZEQ_AI_DialogueHelpAcknowledgement(
					responderPersonality,
					language
				);

			Q_strncpyz(
				zeqAIDialoguePendingText[selectedClientNum],
				acknowledgement,
				sizeof(
					zeqAIDialoguePendingText[selectedClientNum]
				)
			);
			Q_strncpyz(
				zeqAIDialoguePendingEvent[selectedClientNum],
				"combat_help_ack",
				sizeof(
					zeqAIDialoguePendingEvent[selectedClientNum]
				)
			);

			responseDelay =
				1400
				+ responder * 550
				+ (
					level.time
					+ selectedClientNum * 131
				) % 351;
			zeqAIDialogueSpeakTime[selectedClientNum] =
				level.time + responseDelay;
			zeqAIDialogueCooldownUntil[selectedClientNum] =
				zeqAIDialogueSpeakTime[selectedClientNum]
				+ ZEQ_AI_DIALOGUE_AUTONOMOUS_COOLDOWN;
			zeqAIDialoguePendingReplyTarget[selectedClientNum] = -1;
			zeqAIDialogueExternalRequestId[selectedClientNum] = 0;
			zeqAIDialoguePreferredLanguage[selectedClientNum] =
				language;
			zeqAIDialogueAmbientGlobalUntil =
				zeqAIDialogueSpeakTime[selectedClientNum] + 8000;

			G_Printf(
				"ZEQ AI HELP: bot %d confirma ayuda al bot %d en %d ms, idioma %s\n",
				selectedClientNum,
				speakerNum,
				responseDelay,
				ZEQ_AI_DialogueLanguageName( language )
			);
		}
		count++;
	}

	return count;
}


/*
==================
ZEQ_AI_DialogueConsiderHelpRequest

Un bot herido pide apoyo cuando recibe una agresion real. La peticion
se convierte en la orden HELP ya existente para sus aliados y se anuncia
con un pequeno retraso para que la conversacion no parezca instantanea.
==================
*/
void ZEQ_AI_DialogueConsiderHelpRequest(
	gentity_t *bot,
	gentity_t *attacker
) {
	gentity_t *candidate;
	const char *message;
	int clientNum;
	int candidateNum;
	int maximumPower;
	int currentHealth;
	int variation;
	int delay;
	int allyCount;
	int aggressors;
	zeqAIDialogueLanguage_t language;

	clientNum = ZEQ_AI_DialogueClientIndex( bot );

	if (
		clientNum < 0
		|| !( bot->r.svFlags & SVF_BOT )
		|| !attacker
		|| !attacker->client
		|| attacker == bot
		|| !ZEQ_AI_DialogueEntityAlive( bot )
		|| !ZEQ_AI_DialogueEntityAlive( attacker )
		|| ZEQ_AI_AreAllies( bot, attacker )
		|| zeqAIDialogueHelpCooldownUntil[clientNum]
			> level.time
	) {
		return;
	}

	maximumPower =
		bot->client->ps.powerLevel[plMaximum];
	currentHealth =
		bot->client->ps.powerLevel[plHealth];

	aggressors=0;
	for(candidateNum=0;candidateNum<level.maxclients;candidateNum++) {
		candidate=&g_entities[candidateNum];
		if(candidate==bot || !ZEQ_AI_DialogueEntityAlive(candidate) || ZEQ_AI_AreAllies(bot,candidate)) continue;
		if(candidate->client->ps.lockedTarget==clientNum+1 && Distance(bot->client->ps.origin,candidate->client->ps.origin)<2000) aggressors++;
	}
	if (
		maximumPower <= 0
		|| (currentHealth > maximumPower*0.45f && aggressors<2)
	) {
		return;
	}

	/*
	 * Entregar HELP a cada bot aliado. Si el unico aliado vivo es
	 * humano, conservar igualmente la peticion publica en el chat.
	 */
	allyCount = ZEQ_AI_DialogueIssueHelpOrder( bot );

	if ( allyCount <= 0 ) {
		for (
			candidateNum = 0;
			candidateNum < level.maxclients;
			candidateNum++
		) {
			candidate = &g_entities[candidateNum];

			if (
				candidate == bot
				|| !candidate->client
				|| candidate->client->pers.connected
					!= CON_CONNECTED
				|| !ZEQ_AI_DialogueEntityAlive( candidate )
				|| !ZEQ_AI_AreAllies( bot, candidate )
			) {
				continue;
			}

			allyCount = 1;
			break;
		}
	}

	if ( allyCount <= 0 ) {
		return;
	}
	ascHelpUntil[clientNum]=level.time+12000;
	ascHelpSession[clientNum]=bot->client->pers.enterTime;
	ascHelpSpawn[clientNum]=bot->client->ps.persistant[PERS_SPAWN_COUNT];

	variation =
		( level.time + clientNum * 193 ) % 401;
	delay = 600 + variation;

	language =
		zeqAIDialoguePreferredLanguage[clientNum];

	if (language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE) {
		message = zeqAIPortugueseHelpRequest[(level.time / 1000 + clientNum) % 3];
	} else if ( language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH ) {
		switch ( ( level.time / 1000 + clientNum ) % 3 ) {
			case 0:
				message = "I need help!";
				break;
			case 1:
				message = "Allies, I need backup!";
				break;
			default:
				message = "Cover me, I am in trouble!";
				break;
		}
	} else {
		switch ( ( level.time / 1000 + clientNum ) % 3 ) {
			case 0:
				message = "Necesito ayuda!";
				break;
			case 1:
				message = "Aliados, necesito apoyo!";
				break;
			default:
				message = "Cubranme, estoy en problemas!";
				break;
		}
	}

	/*
	 * La orden tactica se emite aunque el bot ya tenga otra frase
	 * pendiente. Una peticion visible desplaza charla ambiental o el
	 * aviso personal de salud critica, porque los refuerzos ya recibieron
	 * la orden y responderan pocos instantes despues.
	 */
	if (
		zeqAIDialoguePendingText[clientNum][0]
		&& (
			!Q_stricmpn(
				zeqAIDialoguePendingEvent[clientNum],
				"ambient_",
				8
			)
			|| !Q_stricmp(
				zeqAIDialoguePendingEvent[clientNum],
				"combat_critical"
			)
		)
	) {
		zeqAIDialoguePendingText[clientNum][0] = '\0';
		zeqAIDialoguePendingEvent[clientNum][0] = '\0';
		zeqAIDialogueSpeakTime[clientNum] = 0;
		zeqAIDialogueCooldownUntil[clientNum] = 0;
		zeqAIDialoguePendingReplyTarget[clientNum] = -1;
		zeqAIDialogueExternalRequestId[clientNum] = 0;
	}

	if (
		zeqAIDialoguePendingText[clientNum][0] == '\0'
		&& zeqAIDialogueCooldownUntil[clientNum]
			<= level.time
	) {
		Q_strncpyz(
			zeqAIDialoguePendingText[clientNum],
			message,
			sizeof( zeqAIDialoguePendingText[clientNum] )
		);

		Q_strncpyz(
			zeqAIDialoguePendingEvent[clientNum],
			"help_request",
			sizeof( zeqAIDialoguePendingEvent[clientNum] )
		);

		zeqAIDialogueSpeakTime[clientNum] =
			level.time + delay;
		zeqAIDialogueCooldownUntil[clientNum] =
			zeqAIDialogueSpeakTime[clientNum]
			+ ZEQ_AI_DIALOGUE_AUTONOMOUS_COOLDOWN;
		zeqAIDialoguePendingReplyTarget[clientNum] = -1;
	}

	zeqAIDialogueHelpCooldownUntil[clientNum] =
		level.time + 24000 + variation;
}

void ZEQ_AI_DialogueAnnounceFleePursuit(
	gentity_t *bot,
	qboolean spare
) {
	const char *message;
	const char *eventName;
	int clientNum;
	int delay;
	zeqAIDialogueLanguage_t language;

	clientNum = ZEQ_AI_DialogueClientIndex( bot );
	if ( clientNum < 0 || !( bot->r.svFlags & SVF_BOT )
		|| !ZEQ_AI_DialogueEntityAlive( bot ) ) return;
	if ( zeqAIDialoguePendingText[clientNum][0]
		|| zeqAIDialogueCooldownUntil[clientNum] > level.time ) return;

	language = zeqAIDialoguePreferredLanguage[clientNum];
	delay = 250 + ( ( level.time + clientNum * 71 ) % 351 );
	eventName = spare ? "flee_spared" : "flee_pursuit";

	if (language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE) {
		message = spare ? "Va. Recupere suas forcas. Vou esperar."
			: zeqAIPortuguesePursuit[(level.time / 1000 + clientNum) % 3];
	} else if ( language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH ) {
		if ( spare ) {
			message = "Go. Recover your strength. I will wait.";
		} else {
			switch ( ( level.time / 1000 + clientNum ) % 3 ) {
				case 0: message = "You will not escape me!"; break;
				case 1: message = "Running will not save you!"; break;
				default: message = "I will not let you get away!"; break;
			}
		}
	} else {
		if ( spare ) {
			message = "Ve. Recupera tus fuerzas. Te esperare.";
		} else {
			switch ( ( level.time / 1000 + clientNum ) % 3 ) {
				case 0: message = "No te dejare escapar!"; break;
				case 1: message = "Huir no te salvara!"; break;
				default: message = "No vas a escapar de mi!"; break;
			}
		}
	}

	Q_strncpyz( zeqAIDialoguePendingText[clientNum], message,
		sizeof( zeqAIDialoguePendingText[clientNum] ) );
	Q_strncpyz( zeqAIDialoguePendingEvent[clientNum], eventName,
		sizeof( zeqAIDialoguePendingEvent[clientNum] ) );
	zeqAIDialogueSpeakTime[clientNum] = level.time + delay;
	zeqAIDialogueCooldownUntil[clientNum] =
		zeqAIDialogueSpeakTime[clientNum] + ZEQ_AI_DIALOGUE_AUTONOMOUS_COOLDOWN;
	zeqAIDialoguePendingReplyTarget[clientNum] = -1;
}


void ZEQ_AI_SparringRestReply(gentity_t *bot,gentity_t *partner) {
	zeqAIDialogueLanguage_t language=ZEQ_AI_DIALOGUE_LANGUAGE_SPANISH;
	ZEQ_AI_DialogueGetPlayerLanguage(partner,&language);
	G_Say(bot,partner,SAY_TELL,language==ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH?
		"Let's take a break and recover. Tell me when you want to spar again.":
		language==ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE?
		"Vamos fazer uma pausa para recuperar. Avise quando quiser treinar de novo.":
		"Hagamos una pausa para recuperarnos. Avisame cuando quieras entrenar otra vez.");
}

void G_TopPrivateHelp(gentity_t *speaker,gentity_t *recipient,const char *text) {
	qboolean cancel;
	if(!(recipient->r.svFlags & SVF_BOT) || !BG_TournamentIsKnockedOut(&speaker->client->ps)
		|| !ZEQ_AI_AreAllies(speaker,recipient)) return;
	if(ZEQ_AI_DialogueDetectOrder(text,&cancel)==ZEQ_AI_DIALOGUE_ORDER_HELP && !cancel)
		G_TopRequestHelp(speaker);
}

void ZEQ_AI_DialogueOnPlayerChat(
	gentity_t *speaker,
	const char *text
) {
	gentity_t *candidate;
	gentity_t *selectedBot;
	gentity_t *requestedCombatTarget;
	gentity_t *socialOrderTarget;
	const zeqAIPersonality_t *personality;
	const zeqAIPersonality_t *selectedPersonality;
	const char *response;
	const char *visibleMention;
	const char *characterMention;
	const char *candidateMention;
	vec3_t difference;
	char cleanName[MAX_NETNAME];
	char memoryResponse[MAX_SAY_TEXT];
	float distanceSquared;
	float bestDistanceSquared;
	int candidateNum;
	int selectedNum;
	int speakerNum;
	int mentionPriority;
	int bestMentionPriority;
	int mentionPosition;
	int bestMentionPosition;
	int requestedTargetNum;
	int requestedMentionPriority;
	int bestRequestedMentionPriority;
	int bestRequestedMentionPosition;
	int delay;
	int variation;
	int requestDuration;
	int orderDuration;
	int socialOrderTargetNum;
	int socialOrderMentionPosition;
	int bestSocialOrderMentionPosition;
	int externalRequestId;
	zeqAIDialogueIntent_t intent;
	zeqAIDialogueIntent_t relationshipIntent;
	zeqAIDialogueContext_t context;
	zeqAIDialogueLanguage_t language;
	zeqAIDialogueOrder_t socialOrder;
	qboolean visibleNameMentioned;
	qboolean characterMentioned;
	qboolean cancelOrder;
	qboolean orderHandled,spar,rest;
    qboolean recruit, command, directAttack;
    extern vmCvar_t g_struggleOrders;

	if (
		!speaker
		|| !speaker->client
		|| !text
		|| !text[0]
		|| ( speaker->r.svFlags & SVF_BOT )
	) {
		return;
	}

	speakerNum = (int)( speaker - g_entities );
	spar=Q_stristr(text,"entrenemos") || Q_stristr(text,"vamos a entrenar") || Q_stristr(text,"quieres entrenar")
		|| Q_stristr(text,"spar with me") || Q_stristr(text,"let's spar") || Q_stristr(text,"let us train")
		|| Q_stristr(text,"vamos treinar") || Q_stristr(text,"quer treinar");
	rest=Q_stristr(text,"recuperate") || Q_stristr(text,"recupérate") || Q_stristr(text,"descansemos")
		|| Q_stristr(text,"vamos descansar") || Q_stristr(text,"let's rest") || Q_stristr(text,"take a break");
	if(g_gametype.integer!=GT_STRUGGLE || g_ascendantBattleRoyale.integer || g_ascendantRounds.integer
		|| g_ascendantPowerTournament.integer)spar=rest=qfalse;

	language = ZEQ_AI_DIALOGUE_LANGUAGE_SPANISH;

	/*
	 * Recuperar primero la preferencia anterior. Si el mensaje
	 * actual contiene señales claras de otro idioma, la detección
	 * lo sustituirá y guardará la nueva elección.
	 */
	ZEQ_AI_DialogueGetPlayerLanguage(
		speaker,
		&language
	);

	language =
		ZEQ_AI_DialogueDetectLanguage(
			text,
			language
		);

	ZEQ_AI_DialogueStorePlayerLanguage(
		speaker,
		language
	);
	/* Parse HELP before choosing a conversational responder: a KO request
	 * remains visible even if all bots are busy or on dialogue cooldown. */
	socialOrder=ZEQ_AI_DialogueDetectOrder(text,&cancelOrder);
	if(socialOrder==ZEQ_AI_DIALOGUE_ORDER_HELP && !cancelOrder) G_TopRequestHelp(speaker);
	if(BG_TournamentIsKnockedOut(&speaker->client->ps)) return;
    recruit=g_struggleOrders.integer && g_gametype.integer==GT_STRUGGLE
        && !g_ascendantRounds.integer && !g_ascendantBattleRoyale.integer
        && !g_ascendantPowerTournament.integer && !g_ascendantTournament.integer
        && speaker->client->sess.sessionTeam!=TEAM_SPECTATOR && ZEQ_AI_DialogueEntityAlive(speaker);
    directAttack=recruit && !cancelOrder && socialOrder==ZEQ_AI_DIALOGUE_ORDER_NONE
        && (ZEQ_AI_DialogueContainsWord(text,"ataca") || ZEQ_AI_DialogueContainsWord(text,"ataque")
            || ZEQ_AI_DialogueContainsWord(text,"attack"));
    command=recruit && (socialOrder==ZEQ_AI_DIALOGUE_ORDER_FOLLOW
        || socialOrder==ZEQ_AI_DIALOGUE_ORDER_WAIT || socialOrder==ZEQ_AI_DIALOGUE_ORDER_HELP || cancelOrder);

	selectedBot = NULL;
	selectedPersonality = NULL;
	selectedNum = -1;
	bestMentionPriority = -1;
	bestMentionPosition = 999999999;
	bestDistanceSquared = 999999999.0f;

	for (
		candidateNum = 0;
		candidateNum < level.maxclients;
		candidateNum++
	) {
		candidate = &g_entities[candidateNum];

		if (
			!candidate->inuse
			|| !candidate->client
			|| candidate->client->pers.connected
				!= CON_CONNECTED
			|| !( candidate->r.svFlags & SVF_BOT )
			|| (
				!ZEQ_AI_DialogueEntityAlive( candidate )
				&& ZEQ_AI_RoundsGetBreakType()
					== ZEQ_AI_ROUND_BREAK_NONE
			)
			|| ((!directAttack && !command && !spar && !rest) && (zeqAIDialogueCooldownUntil[candidateNum]>level.time
				|| zeqAIDialoguePendingText[candidateNum][0]))
		) {
			continue;
		}

		Q_strncpyz(
			cleanName,
			candidate->client->pers.netname,
			sizeof( cleanName )
		);

		Q_CleanStr( cleanName );

		personality =
			ZEQ_AI_PersonalityGet( candidate );

		visibleMention =
			cleanName[0]
				? Q_stristr( text, cleanName )
				: NULL;

		characterMention =
			personality
				? Q_stristr(
					text,
					personality->displayName
				)
				: NULL;

		visibleNameMentioned =
			visibleMention ? qtrue : qfalse;

		characterMentioned =
			characterMention ? qtrue : qfalse;

		/*
		 * Mencionar el nombre visible tiene prioridad sobre
		 * mencionar solamente al personaje. Si no se menciona
		 * ninguno, el bot disponible mas cercano puede responder
		 * como participante de una conversacion general.
		 */
		if ( visibleNameMentioned ) {
			mentionPriority = 2;
			candidateMention = visibleMention;
		} else if ( characterMentioned ) {
			mentionPriority = 1;
			candidateMention = characterMention;
		} else {
			mentionPriority = 0;
			candidateMention = NULL;
		}

		mentionPosition =
			candidateMention
				? (int)( candidateMention - text )
				: 999999999;

		VectorSubtract(
			candidate->client->ps.origin,
			speaker->client->ps.origin,
			difference
		);

		distanceSquared =
			VectorLengthSquared( difference );

        /* Name wins, then lock-on, current follower, then nearest.
         * An unaddressed stop must not enlist a passing enemy. */
        if (command && !mentionPriority) {
            if (speaker->client->ps.lockedTarget == candidateNum+1) distanceSquared=-3;
            else if (zeqAIDialogueOrderIssuer[candidateNum]==speakerNum
                && zeqAIDialogueOrder[candidateNum]!=ZEQ_AI_DIALOGUE_ORDER_NONE) distanceSquared=-2;
            else if (ZEQ_AI_AreAllies(candidate,speaker)) distanceSquared=distanceSquared/(1+distanceSquared);
            else if (socialOrder==ZEQ_AI_DIALOGUE_ORDER_WAIT || cancelOrder) continue;
        }

		if (
			(
				mentionPriority > 0
				&& (
					bestMentionPriority <= 0
					|| mentionPosition
						< bestMentionPosition
					|| (
						mentionPosition
							== bestMentionPosition
						&& mentionPriority
							> bestMentionPriority
					)
				)
			)
			|| (
				mentionPriority == 0
				&& bestMentionPriority < 0
			)
			|| (
				mentionPriority == 0
				&& bestMentionPriority == 0
				&& distanceSquared
					< bestDistanceSquared
			)
		) {
			selectedBot = candidate;
			selectedPersonality = personality;
			selectedNum = candidateNum;
			bestMentionPriority = mentionPriority;
			bestMentionPosition = mentionPosition;
			bestDistanceSquared = distanceSquared;
		}
	}

	{
		gentity_t *partner=G_SparringPartner(speaker);
		int order=cancelOrder?ZEQ_AI_DIALOGUE_ORDER_NONE:socialOrder;
		if (!spar && !rest && (cancelOrder || order==ZEQ_AI_DIALOGUE_ORDER_WAIT
			|| order==ZEQ_AI_DIALOGUE_ORDER_FOLLOW) && partner
			&& (bestMentionPriority<=0 || selectedBot==partner)
			&& G_SparringOrder(partner,speaker,order)) {
			const char *reply=cancelOrder
				? (language==ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH ? "Ready when you are."
					: language==ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE ? "Pronto quando voce estiver." : "Listo cuando quieras.")
				: ZEQ_AI_DialogueOrderResponse(order,qfalse,language);
			G_Say(partner,speaker,SAY_TELL,reply);
			return;
		}
		if ((spar || rest) && partner && bestMentionPriority<=0) {
			selectedBot=partner;
			selectedNum=partner-g_entities;
		}
	}
	if (!selectedBot || selectedNum < 0) return;

	if (spar || rest) {
		gentity_t *partner=G_SparringPartner(speaker);
		if(bestMentionPriority<=0 && partner)selectedBot=partner;
		if(G_SetSparring(selectedBot,speaker,rest)) {
			if(rest)ZEQ_AI_SparringRestReply(selectedBot,speaker);
			else G_Say(selectedBot,speaker,SAY_TELL,language==ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH?
				"Let's spar. Lower your ki and I'll match you.":language==ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE?
				"Vamos treinar. Abaixe seu ki que eu acompanho.":"Entrenemos. Si bajas tu ki, yo tambien.");
		}
		return;
	}

	intent =
		ZEQ_AI_DialogueDetectIntent( text );

	if(directAttack && bestMentionPriority>0) intent=ZEQ_AI_DIALOGUE_CHALLENGE;
    relationshipIntent = intent;

	socialOrder =
		ZEQ_AI_DialogueDetectOrder(
			text,
			&cancelOrder
		);

	/*
	 * FOLLOW puede dirigirse al jugador que habla ("Goku sigueme")
	 * o a otro aliado mencionado despues del receptor de la orden
	 * ("Goku sigue a Vegeta" / "Goku follow Vegeta").
	 */
	socialOrderTarget = speaker;
	socialOrderTargetNum = speakerNum;
	bestSocialOrderMentionPosition = 999999999;

	if (
		(
			socialOrder == ZEQ_AI_DIALOGUE_ORDER_FOLLOW
			|| socialOrder
				== ZEQ_AI_DIALOGUE_ORDER_POWER_STRUGGLE
		)
		&& bestMentionPriority > 0
	) {
		for (
			candidateNum = 0;
			candidateNum < level.maxclients;
			candidateNum++
		) {
			candidate = &g_entities[candidateNum];

			if (
				candidate == selectedBot
				|| !ZEQ_AI_DialogueEntityAlive( candidate )
				|| (
					socialOrder
						== ZEQ_AI_DIALOGUE_ORDER_FOLLOW
					&& !ZEQ_AI_AreAllies(
						selectedBot,
						candidate
					)
				)
			) {
				continue;
			}

			Q_strncpyz(
				cleanName,
				candidate->client->pers.netname,
				sizeof( cleanName )
			);

			Q_CleanStr( cleanName );

			visibleMention =
				cleanName[0]
					? Q_stristr( text, cleanName )
					: NULL;

			characterMention = NULL;

			if ( candidate->r.svFlags & SVF_BOT ) {
				personality =
					ZEQ_AI_PersonalityGet( candidate );

				if ( personality ) {
					characterMention =
						Q_stristr(
							text,
							personality->displayName
						);
				}
			}

			candidateMention =
				visibleMention
					? visibleMention
					: characterMention;

			if ( !candidateMention ) {
				continue;
			}

			socialOrderMentionPosition =
				(int)( candidateMention - text );

			if (
				socialOrderMentionPosition
					<= bestMentionPosition
				|| socialOrderMentionPosition
					>= bestSocialOrderMentionPosition
			) {
				continue;
			}

			socialOrderTarget = candidate;
			socialOrderTargetNum = candidateNum;
			bestSocialOrderMentionPosition =
				socialOrderMentionPosition;
		}
	}

    /* Share team state with targeting, combat and vehicle seats. */
    if (command && !cancelOrder && !ZEQ_AI_AreAllies(selectedBot,speaker)) {
        int owner=zeqAIDialogueOrderIssuer[selectedNum];
        if (owner>=0 && owner<level.maxclients && owner!=speakerNum
            && (zeqAIDialogueOrder[selectedNum]==ZEQ_AI_DIALOGUE_ORDER_FOLLOW
                || zeqAIDialogueOrder[selectedNum]==ZEQ_AI_DIALOGUE_ORDER_WAIT)
            && ZEQ_AI_DialogueEntityAlive(&g_entities[owner]) && ZEQ_AI_AreAllies(selectedBot,&g_entities[owner])) return;
        selectedBot->client->pers.escortLeader=speakerNum+1;
        selectedBot->client->pers.escortSession=speaker->client->pers.ascendantAdminSession;
    }

	/*
	 * Una llamada general de ayuda debe ser respondida por un compañero,
	 * no por el enemigo que casualmente estuviera mas cerca.
	 */
	if (
		socialOrder == ZEQ_AI_DIALOGUE_ORDER_HELP
		&& !ZEQ_AI_AreAllies( selectedBot, speaker )
	) {
		selectedBot = NULL;
		selectedPersonality = NULL;
		selectedNum = -1;
		bestDistanceSquared = 999999999.0f;

		for (
			candidateNum = 0;
			candidateNum < level.maxclients;
			candidateNum++
		) {
			candidate = &g_entities[candidateNum];

			if (
				!( candidate->r.svFlags & SVF_BOT )
				|| !ZEQ_AI_DialogueEntityAlive( candidate )
				|| !ZEQ_AI_AreAllies(
					candidate,
					speaker
				)
			) {
				continue;
			}

			VectorSubtract(
				candidate->client->ps.origin,
				speaker->client->ps.origin,
				difference
			);

			distanceSquared =
				VectorLengthSquared( difference );

			if (
				!selectedBot
				|| distanceSquared
					< bestDistanceSquared
			) {
				selectedBot = candidate;
				selectedNum = candidateNum;
				selectedPersonality =
					ZEQ_AI_PersonalityGet( candidate );
				bestDistanceSquared = distanceSquared;
			}
		}

		if ( !selectedBot || selectedNum < 0 ) {
			return;
		}
	}

	/* Reject hostile issuers before acknowledgements, relationship updates or
	 * order mutation. Even cancellation must not let an enemy control a bot. */
	if((cancelOrder || ZEQ_AI_OrderNeedsAlly(socialOrder))
		&& !ZEQ_AI_AreAllies(selectedBot,speaker)) return;
	orderHandled = qfalse;
	if(!command && !cancelOrder && socialOrder==ZEQ_AI_DIALOGUE_ORDER_FOLLOW && bestMentionPriority>0
		&& !ASC_SocialRoll(rand()%100,60)) {
		if(zeqAIDialogueOrder[selectedNum]==ZEQ_AI_DIALOGUE_ORDER_FOLLOW) {
			zeqAIDialogueOrder[selectedNum]=ZEQ_AI_DIALOGUE_ORDER_NONE;
			zeqAIDialogueOrderIssuer[selectedNum]=-1;zeqAIDialogueOrderUntil[selectedNum]=0;
		}
		G_Say(selectedBot,NULL,SAY_TEAM,ASC_FollowResponse(language,rand()%4));
		return;
	}

	/*
	 * Las ordenes de movimiento requieren una mencion directa.
	 * Una frase general como "esperen" no inmoviliza al bot
	 * que casualmente se encuentre mas cerca.
	 *
	 * La invitación explícita a un choque es la excepción:
	 * si no se menciona un nombre, responde el bot disponible
	 * más cercano, igual que en una conversación general.
	 */
	if (
		(
			command || bestMentionPriority > 0
			|| socialOrder
				== ZEQ_AI_DIALOGUE_ORDER_POWER_STRUGGLE
			|| socialOrder
				== ZEQ_AI_DIALOGUE_ORDER_HELP
		)
		&& (
			socialOrder
				!= ZEQ_AI_DIALOGUE_ORDER_NONE
			|| cancelOrder
		)
	) {
		orderHandled = qtrue;

		zeqAIDialogueRequestedTarget[selectedNum] =
			-1;

		zeqAIDialogueRequestedTargetUntil[selectedNum] =
			0;

		if(cancelOrder && selectedBot->client->pers.escortLeader==speakerNum+1){
            selectedBot->client->pers.escortLeader=selectedBot->client->pers.escortSession=0;
        }
        if ( cancelOrder ) {
			zeqAIDialogueOrder[selectedNum] =
				ZEQ_AI_DIALOGUE_ORDER_NONE;

			zeqAIDialogueOrderIssuer[selectedNum] =
				-1;

			zeqAIDialogueOrderUntil[selectedNum] =
				0;

			G_Printf(
				"ZEQ AI DIALOGUE: bot %d vuelve a su autonomia normal\n",
				selectedNum
			);
		} else {
			orderDuration =
				(
					socialOrder
						== ZEQ_AI_DIALOGUE_ORDER_FOLLOW
					|| socialOrder
						== ZEQ_AI_DIALOGUE_ORDER_WAIT
					|| socialOrder
						== ZEQ_AI_DIALOGUE_ORDER_FLEE_RECOVER
				)
					? 0
					: 30000;

			zeqAIDialogueOrder[selectedNum] =
				socialOrder;

			zeqAIDialogueOrderIssuer[selectedNum] =
				(
					socialOrder == ZEQ_AI_DIALOGUE_ORDER_FOLLOW
					|| socialOrder
						== ZEQ_AI_DIALOGUE_ORDER_POWER_STRUGGLE
				)
					? socialOrderTargetNum
					: speakerNum;

			zeqAIDialogueOrderUntil[selectedNum] =
				(
					socialOrder
						== ZEQ_AI_DIALOGUE_ORDER_FOLLOW
					|| socialOrder
						== ZEQ_AI_DIALOGUE_ORDER_WAIT
					|| socialOrder
						== ZEQ_AI_DIALOGUE_ORDER_FLEE_RECOVER
				)
					? -1
					: level.time + orderDuration;

			/*
			 * Si el segundo participante de un choque también es bot,
			 * entregarle la orden inversa. Ambos ejecutan así la misma
			 * secuencia segura de apuntado, carga y disparo.
			 */
			if (
				socialOrder
					== ZEQ_AI_DIALOGUE_ORDER_POWER_STRUGGLE
				&& socialOrderTarget
				&& socialOrderTarget != speaker
				&& ( socialOrderTarget->r.svFlags & SVF_BOT )
				&& socialOrderTargetNum >= 0
				&& socialOrderTargetNum < MAX_CLIENTS
			) {
				zeqAIDialogueOrder[socialOrderTargetNum] =
					ZEQ_AI_DIALOGUE_ORDER_POWER_STRUGGLE;

				zeqAIDialogueOrderIssuer[socialOrderTargetNum] =
					selectedNum;

				zeqAIDialogueOrderUntil[socialOrderTargetNum] =
					level.time + orderDuration;

				G_Printf(
					"ZEQ AI DIALOGUE: choque coordinado entre bots %d y %d durante %d ms\n",
					selectedNum,
					socialOrderTargetNum,
					orderDuration
				);
			}

			if (
				socialOrder
					== ZEQ_AI_DIALOGUE_ORDER_FOLLOW
			) {
				G_Printf(
					"ZEQ AI DIALOGUE: bot %d seguira al jugador hasta recibir otra orden\n",
					selectedNum
				);
			} else if (
				socialOrder
					== ZEQ_AI_DIALOGUE_ORDER_WAIT
			) {
				G_Printf(
					"ZEQ AI DIALOGUE: bot %d esperara hasta recibir otra orden\n",
					selectedNum
				);
			} else {
				G_Printf(
					"ZEQ AI DIALOGUE: bot %d recibe orden social %d durante %d ms\n",
					selectedNum,
					(int)socialOrder,
					orderDuration
				);
			}
		}

		if (
			!cancelOrder
			&& socialOrder
				== ZEQ_AI_DIALOGUE_ORDER_HELP
		) {
			G_Printf(
				"ZEQ AI TEAM: %d aliados responden a la ayuda del jugador %d\n",
				ZEQ_AI_DialogueIssueHelpOrder( speaker ),
				speakerNum
			);
		}

		intent =
			ZEQ_AI_DIALOGUE_ACKNOWLEDGEMENT;
	}

	ZEQ_AI_DialogueUpdateRelationship(
		selectedNum,
		speaker,
		relationshipIntent,
		socialOrder,
		cancelOrder,
		selectedPersonality
	);

	/*
	 * Por defecto, un desafio se entiende como una invitacion
	 * del jugador que escribio el mensaje.
	 *
	 * Si aparece otro jugador o bot por nombre, ese segundo
	 * personaje se convierte en el objetivo solicitado.
	 *
	 * Ejemplo:
	 *     Goku pelea con Vegeta
	 *     receptor: Goku
	 *     objetivo: Vegeta
	 */
	requestedCombatTarget = speaker;
	requestedTargetNum = speakerNum;
	bestRequestedMentionPriority = -1;
	bestRequestedMentionPosition = 999999999;

	if ( intent == ZEQ_AI_DIALOGUE_CHALLENGE ) {
		for (
			candidateNum = 0;
			candidateNum < level.maxclients;
			candidateNum++
		) {
			candidate = &g_entities[candidateNum];

			if (
				candidate == selectedBot
				|| !ZEQ_AI_DialogueEntityAlive(
					candidate
				)
				|| ZEQ_AI_AreAllies(
					selectedBot,
					candidate
				)
			) {
				continue;
			}

			Q_strncpyz(
				cleanName,
				candidate->client->pers.netname,
				sizeof( cleanName )
			);

			Q_CleanStr( cleanName );

			visibleMention =
				cleanName[0]
					? Q_stristr( text, cleanName )
					: NULL;

			characterMention = NULL;

			if ( candidate->r.svFlags & SVF_BOT ) {
				personality =
					ZEQ_AI_PersonalityGet(
						candidate
					);

				if ( personality ) {
					characterMention =
						Q_stristr(
							text,
							personality->displayName
						);
				}
			}

			if ( visibleMention ) {
				requestedMentionPriority = 2;
				candidateMention = visibleMention;
			} else if ( characterMention ) {
				requestedMentionPriority = 1;
				candidateMention = characterMention;
			} else {
				continue;
			}

			mentionPosition =
				(int)( candidateMention - text );

			/*
			 * El objetivo debe aparecer despues del bot al que
			 * se dio la orden. Esto evita que dos bots con el
			 * mismo modelo interpreten la primera mencion como
			 * receptor y objetivo simultaneamente.
			 */
			if (
				bestMentionPriority > 0
				&& mentionPosition
					<= bestMentionPosition
			) {
				continue;
			}

			if (
				requestedMentionPriority
					> bestRequestedMentionPriority
				|| (
					requestedMentionPriority
						== bestRequestedMentionPriority
					&& mentionPosition
						< bestRequestedMentionPosition
				)
			) {
				requestedCombatTarget = candidate;
				requestedTargetNum = candidateNum;
				bestRequestedMentionPriority =
					requestedMentionPriority;
				bestRequestedMentionPosition =
					mentionPosition;
			}
		}
	}

    /* Only a named recipient and a distinct, valid target recruit an escort.
     * A challenge to the speaker and an order against a friend never do. */
    if(directAttack && bestMentionPriority>0 && requestedCombatTarget!=speaker
       && !ZEQ_AI_AreAllies(selectedBot,speaker)){
        int previous=selectedBot->client->pers.escortLeader-1;
        if(ZEQ_AI_AreAllies(speaker,requestedCombatTarget))return;
        if(previous>=0 && previous<level.maxclients && previous!=speakerNum
            && ZEQ_AI_AreAllies(selectedBot,&g_entities[previous]))return;
        selectedBot->client->pers.escortLeader=speakerNum+1;
        selectedBot->client->pers.escortSession=speaker->client->pers.ascendantAdminSession;
    }

	/*
	 * Los comentarios autonomos posteriores conservaran el ultimo
	 * idioma en el que un jugador se dirigio a este bot.
	 */
	zeqAIDialoguePreferredLanguage[selectedNum] =
		language;

	context =
		ZEQ_AI_DialogueGetContext( selectedBot );

	/*
	 * Un desafio directo crea una preferencia temporal.
	 *
	 * - No se acepta desde espectador.
	 * - No se usa contra companeros en modos por equipos.
	 * - No interrumpe una recuperacion activa.
	 * - aggression determina cuanto tiempo recuerda al retador.
	 */
	if (
		intent == ZEQ_AI_DIALOGUE_CHALLENGE
		&& socialOrder
			!= ZEQ_AI_DIALOGUE_ORDER_POWER_STRUGGLE
		&& context
			!= ZEQ_AI_DIALOGUE_CONTEXT_RECOVERY
		&& requestedTargetNum >= 0
		&& requestedTargetNum < MAX_CLIENTS
		&& ZEQ_AI_DialogueEntityAlive(
			requestedCombatTarget
		)
		&& !ZEQ_AI_AreAllies(
			selectedBot,
			requestedCombatTarget
		)
	) {
		/*
		 * Una orden de combate nueva cancela FOLLOW o WAIT.
		 */
		zeqAIDialogueOrder[selectedNum] =
			ZEQ_AI_DIALOGUE_ORDER_NONE;

		zeqAIDialogueOrderIssuer[selectedNum] = -1;
		zeqAIDialogueOrderUntil[selectedNum] = 0;

		requestDuration = 60000;

		if ( selectedPersonality ) {
			requestDuration +=
				(int)(
					selectedPersonality->aggression
					* 30000.0f
				);
		}

		zeqAIDialogueRequestedTarget[selectedNum] =
			requestedTargetNum;

		zeqAIDialogueRequestedTargetUntil[selectedNum] =
			level.time + requestDuration;

		G_Printf(
			"ZEQ AI DIALOGUE: bot %d recibe la orden de enfrentar al objetivo %d durante %d ms\n",
			selectedNum,
			requestedTargetNum,
			requestDuration
		);
	}

	if ( orderHandled ) {
		if (
			!cancelOrder
			&& socialOrder
				== ZEQ_AI_DIALOGUE_ORDER_FOLLOW
			&& socialOrderTarget
			&& socialOrderTarget != speaker
		) {
			Q_strncpyz(
				cleanName,
				socialOrderTarget->client->pers.netname,
				sizeof( cleanName )
			);

			Q_CleanStr( cleanName );

			Com_sprintf(
				memoryResponse,
				sizeof( memoryResponse ),
				language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH
					? "Understood. I'll follow %s."
					: language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE
						? "Entendido. Vou seguir %s."
						: "Entendido. Seguire a %s.",
				cleanName
			);

			response = memoryResponse;
		} else if (
			!cancelOrder
			&& socialOrder
				== ZEQ_AI_DIALOGUE_ORDER_POWER_STRUGGLE
			&& socialOrderTarget
			&& socialOrderTarget != speaker
		) {
			Q_strncpyz(
				cleanName,
				socialOrderTarget->client->pers.netname,
				sizeof( cleanName )
			);

			Q_CleanStr( cleanName );

			Com_sprintf(
				memoryResponse,
				sizeof( memoryResponse ),
				language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH
					? "Understood. I'll clash powers with %s."
					: language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE
						? "Entendido. Vou disputar um choque de poderes com %s."
						: "Entendido. Hare un choque de poderes con %s.",
				cleanName
			);

			response = memoryResponse;
		} else {
			response =
				ZEQ_AI_DialogueOrderResponse(
					socialOrder,
					cancelOrder,
					language
				);
		}
	} else if ( intent == ZEQ_AI_DIALOGUE_MEMORY ) {
		ZEQ_AI_DialogueBuildMemoryResponse(
			selectedNum,
			speaker,
			language,
			memoryResponse,
			sizeof( memoryResponse )
		);

		response = memoryResponse;
	} else {
		response =
			ZEQ_AI_DialogueResponse(
				selectedNum,
				selectedPersonality,
				intent,
				context,
				language
			);
	}

	Q_strncpyz(
		zeqAIDialoguePendingText[selectedNum],
		response,
		sizeof(
			zeqAIDialoguePendingText[selectedNum]
		)
	);

	Q_strncpyz(
		zeqAIDialoguePendingEvent[selectedNum],
		"direct",
		sizeof( zeqAIDialoguePendingEvent[selectedNum] )
	);

	/*
	 * Una respuesta a un jugador no debe iniciar una cadena
	 * automatica entre bots.
	 */
	zeqAIDialoguePendingReplyTarget[selectedNum] =
		-1;

	Q_strncpyz(
		zeqAIDialogueLastText[selectedNum],
		response,
		sizeof(
			zeqAIDialogueLastText[selectedNum]
		)
	);

	variation =
		(
			level.time
			+ selectedNum * 137
		) % 351;

	delay =
		650
		+ variation;

	if ( selectedPersonality ) {
		delay +=
			(int)(
				( 1.0f - selectedPersonality->reaction )
				* 1200.0f
			);
	}

    if(command && orderHandled) delay=250+variation;
	zeqAIDialogueExternalRequestId[selectedNum] = 0;

	if (
		trap_Cvar_VariableIntegerValue(
			"g_ascendantLLM"
		)
	) {
		externalRequestId =
			zeqAIDialogueNextExternalRequestId++;

		if ( zeqAIDialogueNextExternalRequestId <= 0 ) {
			zeqAIDialogueNextExternalRequestId = 1;
		}

		zeqAIDialogueExternalRequestId[selectedNum] =
			externalRequestId;

		ZEQ_AI_DialogueEmitExternalRequest(
			externalRequestId,
			selectedBot,
			speaker,
			language,
			context,
			"direct",
			text
		);

		/*
		 * La frase local ya preparada se conserva como respaldo.
		 * Si el puente no responde, se pronunciara a los 15 segundos.
		 */
		if ( delay < ZEQ_AI_LLM_FALLBACK_DELAY ) {
			delay = ZEQ_AI_LLM_FALLBACK_DELAY;
		}
	}

	zeqAIDialogueSpeakTime[selectedNum] =
		level.time + delay;

	zeqAIDialogueCooldownUntil[selectedNum] =
		zeqAIDialogueSpeakTime[selectedNum]
		+ ZEQ_AI_DIALOGUE_COOLDOWN;

	G_Printf(
		"ZEQ AI DIALOGUE: bot %d respondera al jugador %d en %d ms, idioma %s, contexto %s, mensaje %s\n",
		selectedNum,
		(int)( speaker - g_entities ),
		delay,
		ZEQ_AI_DialogueLanguageName( language ),
		ZEQ_AI_DialogueContextName( context ),
		bestMentionPriority > 0
			? "directo"
			: "general"
	);
}

static qboolean ZEQ_AI_DialogueEntityAlive(
	const gentity_t *entity
) {
	if (
		!entity
		|| !entity->inuse
		|| !entity->client
		|| entity->client->pers.connected
			!= CON_CONNECTED
		|| entity->client->sess.sessionTeam
			== TEAM_SPECTATOR
		|| entity->client->ps.pm_type
			== PM_DEAD
		|| (
			entity->client->ps.bitFlags
				& isDead
		)
		|| entity->client->ps.powerLevel[plHealth]
			<= 0
		|| entity->client->ps.powerups[PW_STATE]
			== -2
	) {
		return qfalse;
	}

	return qtrue;
}

gentity_t *ZEQ_AI_DialogueRequestedTarget(
	gentity_t *bot
) {
	gentity_t *target;
	int clientNum;
	int targetClientNum;

	clientNum =
		ZEQ_AI_DialogueClientIndex( bot );

	if (
		clientNum < 0
		|| zeqAIDialogueRequestedTargetUntil[clientNum]
			<= level.time
	) {
		if ( clientNum >= 0 ) {
			zeqAIDialogueRequestedTarget[clientNum] =
				-1;
			zeqAIDialogueRequestedTargetUntil[clientNum] =
				0;
		}

		return NULL;
	}

	targetClientNum =
		zeqAIDialogueRequestedTarget[clientNum];

	if (
		targetClientNum < 0
		|| targetClientNum >= MAX_CLIENTS
	) {
		zeqAIDialogueRequestedTargetUntil[clientNum] =
			0;
		return NULL;
	}

	target = &g_entities[targetClientNum];

	if (
		!ZEQ_AI_DialogueEntityAlive( target )
		|| ZEQ_AI_AreAllies( bot, target )
	) {
		zeqAIDialogueRequestedTarget[clientNum] = -1;
		zeqAIDialogueRequestedTargetUntil[clientNum] =
			0;
		return NULL;
	}

	return target;
}

zeqAIDialogueOrder_t ZEQ_AI_DialogueGetOrder(
	gentity_t *bot,
	gentity_t **issuer
) {
	gentity_t *orderIssuer;
	int clientNum;
	int issuerNum;
	zeqAIDialogueOrder_t order;

	if ( issuer ) {
		*issuer = NULL;
	}

	clientNum =
		ZEQ_AI_DialogueClientIndex( bot );

	if (
		clientNum < 0
		|| (
			zeqAIDialogueOrderUntil[clientNum]
				!= -1
			&& zeqAIDialogueOrderUntil[clientNum]
				<= level.time
		)
	) {
		if ( clientNum >= 0 ) {
			zeqAIDialogueOrder[clientNum] =
				ZEQ_AI_DIALOGUE_ORDER_NONE;

			zeqAIDialogueOrderIssuer[clientNum] =
				-1;

			zeqAIDialogueOrderUntil[clientNum] =
				0;
		}

		return ZEQ_AI_DIALOGUE_ORDER_NONE;
	}

	order = zeqAIDialogueOrder[clientNum];
	issuerNum=zeqAIDialogueOrderIssuer[clientNum];
	if(ZEQ_AI_OrderNeedsAlly(order)
		&& (issuerNum<0 || issuerNum>=level.maxclients
			|| !ZEQ_AI_DialogueEntityAlive(&g_entities[issuerNum])
			|| !ZEQ_AI_AreAllies(bot,&g_entities[issuerNum]))) {
		zeqAIDialogueOrder[clientNum]=ZEQ_AI_DIALOGUE_ORDER_NONE;
		zeqAIDialogueOrderIssuer[clientNum]=-1;
		zeqAIDialogueOrderUntil[clientNum]=0;
		return ZEQ_AI_DIALOGUE_ORDER_NONE;
	}

	if (
		order == ZEQ_AI_DIALOGUE_ORDER_WAIT
		|| order == ZEQ_AI_DIALOGUE_ORDER_FLEE_RECOVER
	) {
        if(order==ZEQ_AI_DIALOGUE_ORDER_WAIT && issuer && issuerNum>=0 && issuerNum<level.maxclients)
            *issuer=&g_entities[issuerNum];
        return order;
	}

	if (
		order != ZEQ_AI_DIALOGUE_ORDER_FOLLOW
		&& order != ZEQ_AI_DIALOGUE_ORDER_HELP
		&& order
			!= ZEQ_AI_DIALOGUE_ORDER_POWER_STRUGGLE
		&& order != ZEQ_AI_DIALOGUE_ORDER_TRANSFORM
	) {
		return ZEQ_AI_DIALOGUE_ORDER_NONE;
	}

	issuerNum =
		zeqAIDialogueOrderIssuer[clientNum];

	if (
		issuerNum < 0
		|| issuerNum >= MAX_CLIENTS
	) {
		zeqAIDialogueOrder[clientNum] =
			ZEQ_AI_DIALOGUE_ORDER_NONE;

		zeqAIDialogueOrderUntil[clientNum] = 0;
		return ZEQ_AI_DIALOGUE_ORDER_NONE;
	}

	orderIssuer = &g_entities[issuerNum];

	if ( !ZEQ_AI_DialogueEntityAlive( orderIssuer ) ) {
		zeqAIDialogueOrder[clientNum] =
			ZEQ_AI_DIALOGUE_ORDER_NONE;

		zeqAIDialogueOrderIssuer[clientNum] = -1;
		zeqAIDialogueOrderUntil[clientNum] = 0;
		return ZEQ_AI_DIALOGUE_ORDER_NONE;
	}

	if ( issuer ) {
		*issuer = orderIssuer;
	}

	return order;
}


void ZEQ_AI_DialogueClearOrder(
	gentity_t *bot
) {
	int clientNum;

	clientNum =
		ZEQ_AI_DialogueClientIndex( bot );

	if ( clientNum < 0 ) {
		return;
	}

	zeqAIDialogueOrder[clientNum] =
		ZEQ_AI_DIALOGUE_ORDER_NONE;

	zeqAIDialogueOrderIssuer[clientNum] = -1;
	zeqAIDialogueOrderUntil[clientNum] = 0;
}


/*
==================
ZEQ_AI_DialogueRememberBotSpeech

El chat de los bots usa SAY_ALL, por lo que todos los bots conectados
pueden oírlo. Guardar el contenido no programa respuestas por sí mismo.
==================
*/
static void ZEQ_AI_DialogueRememberBotSpeech(
	gentity_t *speaker,
	const char *text
) {
	gentity_t *listener;
	int listenerNum;
	int speakerNum;

	if (
		!speaker
		|| !( speaker->r.svFlags & SVF_BOT )
		|| !text
		|| !text[0]
	) {
		return;
	}

	speakerNum = ZEQ_AI_DialogueClientIndex( speaker );

	if ( speakerNum < 0 ) {
		return;
	}

	for (
		listenerNum = 0;
		listenerNum < level.maxclients;
		listenerNum++
	) {
		listener = &g_entities[listenerNum];

		if (
			listenerNum == speakerNum
			|| !listener->inuse
			|| !listener->client
			|| listener->client->pers.connected
				!= CON_CONNECTED
			|| !( listener->r.svFlags & SVF_BOT )
		) {
			continue;
		}

		zeqAIDialogueLastHeardSpeaker[listenerNum] =
			speakerNum;
		zeqAIDialogueLastHeardTime[listenerNum] =
			level.time;

		Q_strncpyz(
			zeqAIDialogueLastHeardText[listenerNum],
			text,
			sizeof(
				zeqAIDialogueLastHeardText[listenerNum]
			)
		);
	}
}


static const char *ZEQ_AI_DialogueAmbientEventName(
	zeqAIAmbientTopic_t topic
) {
	switch ( topic ) {
		case ZEQ_AI_AMBIENT_TRAINING:
			return "ambient_training";
		case ZEQ_AI_AMBIENT_RIVALRY:
			return "ambient_rivalry";
		case ZEQ_AI_AMBIENT_TEAMWORK:
			return "ambient_teamwork";
		case ZEQ_AI_AMBIENT_POWER:
		default:
			return "ambient_power";
	}
}


static const char *ZEQ_AI_DialogueAmbientOpener(
	const zeqAIPersonality_t *personality,
	zeqAIAmbientTopic_t topic,
	zeqAIDialogueLanguage_t language
) {
	const char *id;

	id = personality ? personality->id : "default";
	if (language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE)
		return zeqAIPortugueseAmbientOpen[topic >= ZEQ_AI_AMBIENT_TRAINING && topic <= ZEQ_AI_AMBIENT_POWER
			? topic : ZEQ_AI_AMBIENT_POWER][ZEQ_AI_PortugueseProfile(id)];

	if ( language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH ) {
		switch ( topic ) {
			case ZEQ_AI_AMBIENT_TRAINING:
				if ( !Q_stricmp( id, "goku" ) ) {
					return "When this is over, I want another training round!";
				}
				if ( !Q_stricmp( id, "vegeta" ) ) {
					return "Do not fall behind. I have not finished yet.";
				}
				if ( !Q_stricmp( id, "piccolo" ) ) {
					return "Your technique still has weaknesses.";
				}
				if ( !Q_stricmp( id, "freezer" ) ) {
					return "At least try to make this entertaining.";
				}
				return "We should test our strength when this is over.";

			case ZEQ_AI_AMBIENT_RIVALRY:
				if ( !Q_stricmp( id, "goku" ) ) {
					return "This is getting interesting! Do not hold back.";
				}
				if ( !Q_stricmp( id, "vegeta" ) ) {
					return "Do not look away. I will show you the difference.";
				}
				if ( !Q_stricmp( id, "piccolo" ) ) {
					return "Watch carefully. I will not repeat this move.";
				}
				if ( !Q_stricmp( id, "freezer" ) ) {
					return "Try not to fall before I am entertained.";
				}
				return "Do not look away. This is only beginning.";

			case ZEQ_AI_AMBIENT_TEAMWORK:
				if ( !Q_stricmp( id, "goku" ) ) return "I will take the front. Cover the other side!";
				if ( !Q_stricmp( id, "vegeta" ) ) return "Handle your side. Do not get in my way.";
				if ( !Q_stricmp( id, "piccolo" ) ) return "Keep formation. I will watch our flank.";
				if ( !Q_stricmp( id, "freezer" ) ) return "Control your side and do not inconvenience me.";
				return "I will cover this side. Watch the other one.";

			case ZEQ_AI_AMBIENT_POWER:
			default:
				if ( !Q_stricmp( id, "goku" ) ) return "That energy is huge... this is getting interesting!";
				if ( !Q_stricmp( id, "vegeta" ) ) return "That increase in power does not impress me.";
				if ( !Q_stricmp( id, "piccolo" ) ) return "That energy changed. Stay alert.";
				if ( !Q_stricmp( id, "freezer" ) ) return "Well... someone is trying to get my attention.";
				return "That energy changed... did you feel it too?";
		}
	}

	switch ( topic ) {
		case ZEQ_AI_AMBIENT_TRAINING:
			if ( !Q_stricmp( id, "goku" ) ) {
				return "Cuando esto termine, quiero otra ronda de entrenamiento!";
			}
			if ( !Q_stricmp( id, "vegeta" ) ) {
				return "No te quedes atras. Todavia no he terminado.";
			}
			if ( !Q_stricmp( id, "piccolo" ) ) {
				return "Tu tecnica todavia tiene puntos debiles.";
			}
			if ( !Q_stricmp( id, "freezer" ) ) {
				return "Al menos intenta hacer esto interesante.";
			}
			return "Deberiamos medir nuestras fuerzas cuando esto termine.";

		case ZEQ_AI_AMBIENT_RIVALRY:
			if ( !Q_stricmp( id, "goku" ) ) {
				return "Esto se pone interesante! No te contengas.";
			}
			if ( !Q_stricmp( id, "vegeta" ) ) {
				return "No apartes la vista. Te mostrare la diferencia.";
			}
			if ( !Q_stricmp( id, "piccolo" ) ) {
				return "Observa bien. No repetire este movimiento.";
			}
			if ( !Q_stricmp( id, "freezer" ) ) {
				return "Procura no caer antes de que me divierta.";
			}
			return "No apartes la vista. Esto apenas comienza.";

		case ZEQ_AI_AMBIENT_TEAMWORK:
			if ( !Q_stricmp( id, "goku" ) ) return "Yo ire al frente. Cubre el otro lado!";
			if ( !Q_stricmp( id, "vegeta" ) ) return "Encargate de tu lado y no te interpongas.";
			if ( !Q_stricmp( id, "piccolo" ) ) return "Mantengan la formacion. Yo vigilare el flanco.";
			if ( !Q_stricmp( id, "freezer" ) ) return "Controla tu lado y procura no incomodarme.";
			return "Yo cubrire este lado. Vigila el otro.";

		case ZEQ_AI_AMBIENT_POWER:
		default:
			if ( !Q_stricmp( id, "goku" ) ) return "Ese Ki es enorme... esto se pone interesante!";
			if ( !Q_stricmp( id, "vegeta" ) ) return "Ese aumento de poder no me impresiona.";
			if ( !Q_stricmp( id, "piccolo" ) ) return "Ese Ki cambio. Mantente alerta.";
			if ( !Q_stricmp( id, "freezer" ) ) return "Vaya... alguien intenta llamar mi atencion.";
			return "Ese Ki cambio... tu tambien lo sentiste?";
	}
}


static const char *ZEQ_AI_DialogueAmbientReply(
	const zeqAIPersonality_t *personality,
	const char *speakerEvent,
	zeqAIDialogueLanguage_t language
) {
	const char *id;

	id = personality ? personality->id : "default";
	if (language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE)
		return zeqAIPortugueseAmbientAnswer[speakerEvent && !Q_stricmp(speakerEvent,"ambient_training") ? 0
			: speakerEvent && !Q_stricmp(speakerEvent,"ambient_rivalry") ? 1
			: speakerEvent && !Q_stricmp(speakerEvent,"ambient_teamwork") ? 2 : 3][ZEQ_AI_PortugueseProfile(id)];

	if ( language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH ) {
		if ( !Q_stricmp( speakerEvent, "ambient_training" ) ) {
			if ( !Q_stricmp( id, "goku" ) ) return "Sure! Training is always a good idea.";
			if ( !Q_stricmp( id, "vegeta" ) ) return "Do not slow me down. I will not wait.";
			if ( !Q_stricmp( id, "piccolo" ) ) return "First prove that you can keep up.";
			if ( !Q_stricmp( id, "freezer" ) ) return "Such naive enthusiasm.";
			return "Agreed. Let us see how far we can go.";
		}
		if ( !Q_stricmp( speakerEvent, "ambient_rivalry" ) ) {
			if ( !Q_stricmp( id, "goku" ) ) return "That is what I wanted to hear. Let us fight seriously!";
			if ( !Q_stricmp( id, "vegeta" ) ) return "Hmph. Try not to disappoint me.";
			if ( !Q_stricmp( id, "piccolo" ) ) return "Words will not decide this fight.";
			if ( !Q_stricmp( id, "freezer" ) ) return "Go ahead. Try to entertain me.";
			return "I am watching. Show me what you can do.";
		}
		if ( !Q_stricmp( speakerEvent, "ambient_teamwork" ) ) {
			if ( !Q_stricmp( id, "vegeta" ) ) return "I do not need cover. Just stay useful.";
			if ( !Q_stricmp( id, "piccolo" ) ) return "Understood. Do not lower your guard.";
			if ( !Q_stricmp( id, "freezer" ) ) return "Do not mistake cooperation for trust.";
			return "Got it! We will handle this together.";
		}

		if ( !Q_stricmp( id, "vegeta" ) ) return "Of course I felt it. Stay focused.";
		if ( !Q_stricmp( id, "piccolo" ) ) return "Yes. Someone is gathering power.";
		if ( !Q_stricmp( id, "freezer" ) ) return "It is hardly worth my concern.";
		return "Yes. Something strong is nearby.";
	}

	if ( !Q_stricmp( speakerEvent, "ambient_training" ) ) {
		if ( !Q_stricmp( id, "goku" ) ) return "Claro! Entrenar siempre es una buena idea.";
		if ( !Q_stricmp( id, "vegeta" ) ) return "No me retrases. No pienso esperarte.";
		if ( !Q_stricmp( id, "piccolo" ) ) return "Primero demuestra que puedes seguir el ritmo.";
		if ( !Q_stricmp( id, "freezer" ) ) return "Que entusiasmo tan ingenuo.";
		return "Acepto. Veamos hasta donde podemos llegar.";
	}
	if ( !Q_stricmp( speakerEvent, "ambient_rivalry" ) ) {
		if ( !Q_stricmp( id, "goku" ) ) return "Eso esperaba. Entonces peleemos en serio!";
		if ( !Q_stricmp( id, "vegeta" ) ) return "Hmph. Procura no decepcionarme.";
		if ( !Q_stricmp( id, "piccolo" ) ) return "Las palabras no decidiran este combate.";
		if ( !Q_stricmp( id, "freezer" ) ) return "Adelante. Intenta entretenerme.";
		return "Estoy observando. Muestrame lo que puedes hacer.";
	}
	if ( !Q_stricmp( speakerEvent, "ambient_teamwork" ) ) {
		if ( !Q_stricmp( id, "vegeta" ) ) return "No necesito cobertura. Solo procura ser util.";
		if ( !Q_stricmp( id, "piccolo" ) ) return "Entendido. No bajes la guardia.";
		if ( !Q_stricmp( id, "freezer" ) ) return "No confundas cooperacion con confianza.";
		return "Entendido! Nos encargaremos juntos.";
	}

	if ( !Q_stricmp( id, "vegeta" ) ) return "Claro que lo senti. Manten la concentracion.";
	if ( !Q_stricmp( id, "piccolo" ) ) return "Si. Alguien esta acumulando poder.";
	if ( !Q_stricmp( id, "freezer" ) ) return "No es algo que deba preocuparme.";
	return "Si. Hay alguien fuerte cerca.";
}


/*
==================
ZEQ_AI_DialogueScheduleBotReply

Programa una unica respuesta del rival a un comentario autonomo.
No establece objetivos ni altera decisiones de combate.
==================
*/
static void ZEQ_AI_DialogueScheduleBotReply(
	gentity_t *speaker,
	gentity_t *listener,
	zeqAIDialogueLanguage_t language,
	const char *speakerEvent,
	const char *speakerText
) {
	const zeqAIPersonality_t *personality;
	const char *response;
	int speakerNum;
	int listenerNum;
	int delay;
	int externalRequestId;
	int variation;
	zeqAIDialogueContext_t context;

	if (
		!speaker
		|| !listener
		|| speaker == listener
		|| !speakerText
		|| !speakerText[0]
		|| !( listener->r.svFlags & SVF_BOT )
		|| (
			!ZEQ_AI_DialogueEntityAlive( listener )
			&& ZEQ_AI_RoundsGetBreakType()
				== ZEQ_AI_ROUND_BREAK_NONE
		)
	) {
		return;
	}

	speakerNum =
		ZEQ_AI_DialogueClientIndex( speaker );

	listenerNum =
		ZEQ_AI_DialogueClientIndex( listener );

	if (
		speakerNum < 0
		|| listenerNum < 0
		|| zeqAIDialoguePendingText[listenerNum][0]
		|| zeqAIDialogueCooldownUntil[listenerNum]
			> level.time
	) {
		return;
	}

	personality =
		ZEQ_AI_PersonalityGet( listener );

	context =
		ZEQ_AI_DialogueGetContext( listener );

	response =
		ZEQ_AI_DialogueResponse(
			listenerNum,
			personality,
			ZEQ_AI_DIALOGUE_GENERIC,
			context,
			language
		);

	/* Respaldo local consciente del suceso, incluso sin LLM. */
	if (
		speakerEvent
		&& !Q_stricmpn(
			speakerEvent,
			"ambient_",
			8
		)
	) {
		response =
			ZEQ_AI_DialogueAmbientReply(
				personality,
				speakerEvent,
				language
			);
	} else if (
		speakerEvent
		&& !Q_stricmp(
			speakerEvent,
			"combat_struggle_start"
		)
	) {
		response =
			ZEQ_AI_DialogueCombatEventResponse(
				personality,
				ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_START,
				language,
				qtrue
			);
	} else if (
		speakerEvent
		&& !Q_stricmp(
			speakerEvent,
			"combat_witness_transform"
		)
	) {
		response =
			ZEQ_AI_DialogueObserverEventResponse(
				personality,
				ZEQ_AI_DIALOGUE_EVENT_WITNESS_TRANSFORM,
				language,
				qtrue
			);
	} else if (
		speakerEvent
		&& !Q_stricmp(
			speakerEvent,
			"transformed"
		)
	) {
		response =
			language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH
				? "I felt it. Your power has increased."
				: language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE
					? "Eu senti. Seu poder aumentou."
					: "Lo senti. Tu poder ha aumentado.";
	} else if (
		speakerEvent
		&& !Q_stricmp(
			speakerEvent,
			"rival_transformed"
		)
	) {
		response =
			language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH
				? "You noticed it. I will not hold back."
				: language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE
					? "Voce percebeu. Nao vou me conter."
					: "Lo notaste. No me contendre.";
	} else if (
		speakerEvent
		&& (
			!Q_stricmp( speakerEvent, "round_break" )
			|| !Q_stricmp( speakerEvent, "match_break" )
		)
	) {
		response =
			language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH
				? "Agreed. We should prepare for what comes next."
				: language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE
					? "Concordo. Devemos nos preparar para o que vem a seguir."
					: "De acuerdo. Debemos prepararnos para lo que sigue.";
	}

	Q_strncpyz(
		zeqAIDialoguePendingText[listenerNum],
		response,
		sizeof(
			zeqAIDialoguePendingText[listenerNum]
		)
	);

	Q_strncpyz(
		zeqAIDialoguePendingEvent[listenerNum],
		speakerEvent && speakerEvent[0]
			? speakerEvent
			: "bot_reply",
		sizeof( zeqAIDialoguePendingEvent[listenerNum] )
	);

	Q_strncpyz(
		zeqAIDialogueLastText[listenerNum],
		response,
		sizeof(
			zeqAIDialogueLastText[listenerNum]
		)
	);

	variation =
		(
			level.time
			+ listenerNum * 149
			+ speakerNum * 67
		) % 451;

	delay = 950 + variation;

	if ( personality ) {
		delay +=
			(int)(
				( 1.0f - personality->reaction )
				* 700.0f
			);
	}

	zeqAIDialogueExternalRequestId[listenerNum] = 0;

	/*
	 * El puente recibe ahora las palabras reales del otro bot.
	 * La respuesta genérica permanece preparada como respaldo.
	 */
	if (
		trap_Cvar_VariableIntegerValue(
			"g_ascendantLLM"
		)
		&& (
			!speakerEvent
			|| (
				Q_stricmpn(
					speakerEvent,
					"ambient_",
					8
				)
				&& Q_stricmpn(
					speakerEvent,
					"combat_",
					7
				)
			)
		)
	) {
		externalRequestId =
			zeqAIDialogueNextExternalRequestId++;

		if ( zeqAIDialogueNextExternalRequestId <= 0 ) {
			zeqAIDialogueNextExternalRequestId = 1;
		}

		zeqAIDialogueExternalRequestId[listenerNum] =
			externalRequestId;

		ZEQ_AI_DialogueEmitExternalRequest(
			externalRequestId,
			listener,
			speaker,
			language,
			context,
			speakerEvent,
			speakerText
		);

		if ( delay < ZEQ_AI_LLM_FALLBACK_DELAY ) {
			delay = ZEQ_AI_LLM_FALLBACK_DELAY;
		}
	}

	zeqAIDialogueSpeakTime[listenerNum] =
		level.time + delay;

	zeqAIDialogueCooldownUntil[listenerNum] =
		zeqAIDialogueSpeakTime[listenerNum]
		+ ZEQ_AI_DIALOGUE_AUTONOMOUS_COOLDOWN;

	zeqAIDialoguePreferredLanguage[listenerNum] =
		language;

	/*
	 * La replica termina aqui: no puede producir otra replica.
	 */
	zeqAIDialoguePendingReplyTarget[listenerNum] =
		-1;

	G_Printf(
		"ZEQ AI DIALOGUE: bot %d respondera al comentario del bot %d en %d ms\n",
		listenerNum,
		speakerNum,
		delay
	);
}


static void ZEQ_AI_DialogueRunBreakChat(
	gentity_t *bot,
	int clientNum,
	zeqAIRoundBreak_t breakType
) {
	static const char *roundSpanish[] = {
		"Buena ronda. Aun no ha terminado.",
		"Necesito recuperar fuerzas para la siguiente.",
		"La proxima ronda sera diferente.",
		"Fue una pelea intensa."
	};
	static const char *roundEnglish[] = {
		"Good round. It is not over yet.",
		"I need to recover for the next one.",
		"The next round will be different.",
		"That was an intense fight."
	};
	static const char *matchSpanish[] = {
		"Buena partida. Fue una gran batalla.",
		"Eso estuvo increible.",
		"Tomemos un descanso antes de volver.",
		"Nos veremos en el siguiente combate."
	};
	static const char *matchEnglish[] = {
		"Good match. That was a great battle.",
		"That was incredible.",
		"Let us rest before we go again.",
		"See you in the next fight."
	};
	static const char *battleRoyaleSpanish[] = {
		"Ese Battle Royale fue intenso. Buena pelea, todos.",
		"El ganador se lo gano. La proxima vez llegare al final.",
		"Casi sobrevivo hasta el final. Volvamos a intentarlo.",
		"Buen combate. Nadie bajo la guardia.",
		"Ahora se quien sera mi objetivo en la siguiente partida.",
		"Sobrevivir entre tantos rivales no fue facil."
	};
	static const char *battleRoyaleEnglish[] = {
		"That Battle Royale was intense. Good fight, everyone.",
		"The winner earned it. Next time I will reach the end.",
		"I almost survived to the end. Let us try again.",
		"Good fight. Nobody lowered their guard.",
		"Now I know who my target will be in the next match.",
		"Surviving against that many rivals was not easy."
	};
	gentity_t *listener;
	const char **phrases;
	int phraseCount;
	int phraseIndex;
	int listenerNum;
	int variation;
	int delay;
	zeqAIDialogueLanguage_t language;

	if (
		!bot
		|| !bot->client
		|| clientNum < 0
		|| clientNum >= MAX_CLIENTS
		|| breakType == ZEQ_AI_ROUND_BREAK_NONE
		|| zeqAIDialoguePendingText[clientNum][0]
		|| zeqAIDialogueCooldownUntil[clientNum] > level.time
		|| zeqAIDialogueNextBreakChatTime > level.time
	) {
		return;
	}

	language = zeqAIDialoguePreferredLanguage[clientNum];

	if ( g_ascendantBattleRoyale.integer ) {
		phrases = language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH
			? battleRoyaleEnglish
			: language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE ? zeqAIPortugueseBattleBreak : battleRoyaleSpanish;
		phraseCount = 6;
	} else if ( breakType == ZEQ_AI_ROUND_BREAK_MATCH ) {
		phrases = language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH
			? matchEnglish
			: language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE ? zeqAIPortugueseMatchBreak : matchSpanish;
		phraseCount = 4;
	} else {
		phrases = language == ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH
			? roundEnglish
			: language == ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE ? zeqAIPortugueseRoundBreak : roundSpanish;
		phraseCount = 4;
	}

	phraseIndex =
		( level.time / 1000 + clientNum * 3 ) % phraseCount;

	Q_strncpyz(
		zeqAIDialoguePendingText[clientNum],
		phrases[phraseIndex],
		sizeof( zeqAIDialoguePendingText[clientNum] )
	);

	Q_strncpyz(
		zeqAIDialoguePendingEvent[clientNum],
		breakType == ZEQ_AI_ROUND_BREAK_MATCH
			? "match_break"
			: "round_break",
		sizeof( zeqAIDialoguePendingEvent[clientNum] )
	);

	Q_strncpyz(
		zeqAIDialogueLastText[clientNum],
		phrases[phraseIndex],
		sizeof( zeqAIDialogueLastText[clientNum] )
	);

	variation = ( level.time + clientNum * 137 ) % 451;
	delay = 700 + variation;
	zeqAIDialogueSpeakTime[clientNum] = level.time + delay;
	zeqAIDialogueCooldownUntil[clientNum] =
		zeqAIDialogueSpeakTime[clientNum]
		+ ZEQ_AI_DIALOGUE_AUTONOMOUS_COOLDOWN;
	zeqAIDialogueNextBreakChatTime =
		zeqAIDialogueSpeakTime[clientNum]
		+ ZEQ_AI_DIALOGUE_BREAK_CHAT_INTERVAL;

	/* Permitir una unica replica de otro participante. */
	zeqAIDialoguePendingReplyTarget[clientNum] = -1;
	for ( listenerNum = 0; listenerNum < level.maxclients; listenerNum++ ) {
		listener = &g_entities[listenerNum];
		if (
			listenerNum == clientNum
			|| !listener->inuse
			|| !listener->client
			|| listener->client->pers.connected != CON_CONNECTED
			|| !( listener->r.svFlags & SVF_BOT )
		) {
			continue;
		}

		zeqAIDialoguePendingReplyTarget[clientNum] = listenerNum;
		break;
	}
}


/*
==================
ZEQ_AI_DialogueRunAmbient

Inicia conversaciones breves de dos turnos entre bots cercanos. El
director global evita que varios pares hablen a la vez y cada bot posee
su propio reloj para repartir naturalmente el protagonismo.
==================
*/
static void ZEQ_AI_DialogueRunAmbient(
	gentity_t *bot,
	int clientNum
) {
	gentity_t *candidate;
	gentity_t *listener;
	const zeqAIPersonality_t *personality;
	const char *opener;
	vec3_t offset;
	float distanceSquared;
	float bestDistanceSquared;
	int candidateNum;
	int listenerNum;
	int lockedClientNum;
	int selection;
	int variation;
	int delay;
	qboolean allies;
	zeqAIAmbientTopic_t topic;
	zeqAIDialogueLanguage_t language;

	if (
		!bot
		|| !bot->client
		|| clientNum < 0
		|| clientNum >= MAX_CLIENTS
		|| zeqAIDialoguePendingText[clientNum][0]
		|| zeqAIDialogueCooldownUntil[clientNum] > level.time
	) {
		return;
	}

	if ( zeqAIDialogueNextAmbientTime[clientNum] <= 0 ) {
		variation =
			( level.time + clientNum * 977 )
			% ZEQ_AI_DIALOGUE_AMBIENT_FIRST_RANGE;
		zeqAIDialogueNextAmbientTime[clientNum] =
			level.time
			+ ZEQ_AI_DIALOGUE_AMBIENT_FIRST_MIN
			+ variation;
		return;
	}

	if (
		zeqAIDialogueNextAmbientTime[clientNum] > level.time
		|| zeqAIDialogueAmbientGlobalUntil > level.time
	) {
		return;
	}

	listener = NULL;
	listenerNum = -1;
	lockedClientNum = bot->client->ps.lockedTarget - 1;
	bestDistanceSquared =
		ZEQ_AI_DIALOGUE_AMBIENT_MAX_DISTANCE
		* ZEQ_AI_DIALOGUE_AMBIENT_MAX_DISTANCE;

	for (
		candidateNum = 0;
		candidateNum < level.maxclients;
		candidateNum++
	) {
		candidate = &g_entities[candidateNum];

		if (
			candidateNum == clientNum
			|| !candidate->inuse
			|| !candidate->client
			|| candidate->client->pers.connected
				!= CON_CONNECTED
			|| !( candidate->r.svFlags & SVF_BOT )
			|| !ZEQ_AI_DialogueEntityAlive( candidate )
			|| zeqAIDialoguePendingText[candidateNum][0]
			|| zeqAIDialogueCooldownUntil[candidateNum]
				> level.time + 2500
		) {
			continue;
		}

		VectorSubtract(
			candidate->r.currentOrigin,
			bot->r.currentOrigin,
			offset
		);
		distanceSquared = DotProduct( offset, offset );

		if ( distanceSquared > bestDistanceSquared ) {
			continue;
		}

		listener = candidate;
		listenerNum = candidateNum;
		bestDistanceSquared = distanceSquared;

		/* El rival al que esta mirando tiene prioridad. */
		if ( candidateNum == lockedClientNum ) {
			break;
		}
	}

	if ( !listener || listenerNum < 0 ) {
		zeqAIDialogueNextAmbientTime[clientNum] =
			level.time + 5000;
		return;
	}

	allies = ZEQ_AI_AreAllies( bot, listener );

	if ( ZEQ_AI_IsRecovering( bot ) ) {
		topic = ZEQ_AI_AMBIENT_POWER;
	} else if ( allies ) {
		topic = ZEQ_AI_AMBIENT_TEAMWORK;
	} else if (
		listenerNum == lockedClientNum
		|| listener->client->ps.lockedTarget - 1
			== clientNum
	) {
		topic = ZEQ_AI_AMBIENT_RIVALRY;
	} else {
		selection =
			(
				level.time / 1000
				+ clientNum * 11
				+ listenerNum * 7
			) % 3;

		if ( selection == 0 ) {
			topic = ZEQ_AI_AMBIENT_TRAINING;
		} else if ( selection == 1 ) {
			topic = ZEQ_AI_AMBIENT_RIVALRY;
		} else {
			topic = ZEQ_AI_AMBIENT_POWER;
		}
	}

	/* No abrir dos conversaciones seguidas sobre el mismo tema. */
	if ( zeqAIDialogueLastAmbientTopic[clientNum] == (int)topic ) {
		if ( allies ) {
			topic = ZEQ_AI_AMBIENT_POWER;
		} else if ( topic == ZEQ_AI_AMBIENT_TRAINING ) {
			topic = ZEQ_AI_AMBIENT_RIVALRY;
		} else if ( topic == ZEQ_AI_AMBIENT_RIVALRY ) {
			topic = ZEQ_AI_AMBIENT_POWER;
		} else {
			topic = ZEQ_AI_AMBIENT_TRAINING;
		}
	}

	personality = ZEQ_AI_PersonalityGet( bot );
	language = zeqAIDialoguePreferredLanguage[clientNum];
	opener = ZEQ_AI_DialogueAmbientOpener(
		personality,
		topic,
		language
	);

	Q_strncpyz(
		zeqAIDialoguePendingText[clientNum],
		opener,
		sizeof( zeqAIDialoguePendingText[clientNum] )
	);
	Q_strncpyz(
		zeqAIDialoguePendingEvent[clientNum],
		ZEQ_AI_DialogueAmbientEventName( topic ),
		sizeof( zeqAIDialoguePendingEvent[clientNum] )
	);
	Q_strncpyz(
		zeqAIDialogueLastText[clientNum],
		opener,
		sizeof( zeqAIDialogueLastText[clientNum] )
	);

	variation =
		( level.time + clientNum * 179 + listenerNum * 73 )
		% 501;
	delay = 650 + variation;
	if ( personality ) {
		delay +=
			(int)( ( 1.0f - personality->reaction ) * 500.0f );
	}

	zeqAIDialogueSpeakTime[clientNum] = level.time + delay;
	zeqAIDialogueCooldownUntil[clientNum] =
		zeqAIDialogueSpeakTime[clientNum]
		+ ZEQ_AI_DIALOGUE_AUTONOMOUS_COOLDOWN;
	zeqAIDialoguePendingReplyTarget[clientNum] = listenerNum;
	zeqAIDialogueExternalRequestId[clientNum] = 0;
	zeqAIDialogueLastAmbientTopic[clientNum] = (int)topic;

	variation =
		( level.time + clientNum * 421 + listenerNum * 101 )
		% ZEQ_AI_DIALOGUE_AMBIENT_INTERVAL_RANGE;
	zeqAIDialogueNextAmbientTime[clientNum] =
		level.time
		+ ZEQ_AI_DIALOGUE_AMBIENT_MIN_INTERVAL
		+ variation;
	zeqAIDialogueAmbientGlobalUntil =
		zeqAIDialogueSpeakTime[clientNum]
		+ ZEQ_AI_DIALOGUE_AMBIENT_GLOBAL_GAP;

	G_Printf(
		"ZEQ AI AMBIENT: bot %d inicia '%s' con bot %d en %d ms\n",
		clientNum,
		ZEQ_AI_DialogueAmbientEventName( topic ),
		listenerNum,
		delay
	);
}


/*
==================
ZEQ_AI_DialogueObserveBattlefield

Actualiza la memoria visual de todos los participantes y devuelve, como
maximo, un suceso nuevo ocurrido cerca. El objetivo bloqueado se omite
porque sus cambios ya son tratados por el sistema de duelo existente.
==================
*/
static zeqAIDialogueEvent_t ZEQ_AI_DialogueObserveBattlefield(
	gentity_t *bot,
	int clientNum,
	int lockedClientNum,
	int *eventTargetNum
) {
	gentity_t *observed;
	vec3_t offset;
	float distanceSquared;
	float maximumDistanceSquared;
	int observedNum;
	int observedTier;
	qboolean observedAlive;
	zeqAIDialogueEvent_t result;

	result = ZEQ_AI_DIALOGUE_EVENT_NONE;
	if ( eventTargetNum ) {
		*eventTargetNum = -1;
	}

	if (
		!bot
		|| !bot->client
		|| clientNum < 0
		|| clientNum >= MAX_CLIENTS
	) {
		return result;
	}

	maximumDistanceSquared =
		ZEQ_AI_DIALOGUE_OBSERVER_DISTANCE
		* ZEQ_AI_DIALOGUE_OBSERVER_DISTANCE;

	for ( observedNum = 0; observedNum < level.maxclients; observedNum++ ) {
		observed = &g_entities[observedNum];

		if (
			observedNum == clientNum
			|| !observed->inuse
			|| !observed->client
			|| observed->client->pers.connected
				!= CON_CONNECTED
		) {
			zeqAIDialogueObservedInitialized[clientNum][observedNum] =
				qfalse;
			continue;
		}

		observedAlive = ZEQ_AI_DialogueEntityAlive( observed );
		observedTier =
			observed->client->ps.powerLevel[plTierCurrent];

		if (
			!zeqAIDialogueObservedInitialized[clientNum][observedNum]
		) {
			zeqAIDialogueObservedInitialized[clientNum][observedNum] =
				qtrue;
			zeqAIDialogueObservedAlive[clientNum][observedNum] =
				observedAlive;
			zeqAIDialogueObservedTier[clientNum][observedNum] =
				observedTier;
			continue;
		}

		VectorSubtract(
			observed->r.currentOrigin,
			bot->r.currentOrigin,
			offset
		);
		distanceSquared = DotProduct( offset, offset );

		if (
			result == ZEQ_AI_DIALOGUE_EVENT_NONE
			&& observedNum != lockedClientNum
			&& distanceSquared <= maximumDistanceSquared
		) {
			if (
				zeqAIDialogueObservedAlive[clientNum][observedNum]
				&& !observedAlive
			) {
				result = ZEQ_AI_AreAllies( bot, observed )
					? ZEQ_AI_DIALOGUE_EVENT_ALLY_DOWN
					: ZEQ_AI_DIALOGUE_EVENT_RIVAL_DOWN;
				if ( eventTargetNum ) {
					*eventTargetNum = observedNum;
				}
			} else if (
				observedAlive
				&& observedTier
					> zeqAIDialogueObservedTier[clientNum][observedNum]
			) {
				result =
					ZEQ_AI_DIALOGUE_EVENT_WITNESS_TRANSFORM;
				if ( eventTargetNum ) {
					*eventTargetNum = observedNum;
				}
			}
		}

		/* Actualizar siempre para no reproducir sucesos descartados. */
		zeqAIDialogueObservedAlive[clientNum][observedNum] =
			observedAlive;
		zeqAIDialogueObservedTier[clientNum][observedNum] =
			observedTier;
	}

	return result;
}


static void ZEQ_AI_DialogueRunAutonomous(
	gentity_t *bot,
	int clientNum
) {
	gentity_t *target;
	const zeqAIPersonality_t *personality;
	const char *response;
	int ownTier;
	int targetClientNum;
	int targetTier;
	int observedEventTargetNum;
	int currentHealth;
	int maximumPower;
	int delay;
	int variation;
	qboolean targetEntityValid;
	qboolean targetAlive;
	qboolean recovering;
	qboolean ownTransformationEvent;
	qboolean rivalTransformationEvent;
	qboolean victoryEvent;
	qboolean recoveryEvent;
	qboolean struggling;
	qboolean critical;
	qboolean struggleStartEvent;
	qboolean struggleEndEvent;
	qboolean criticalEvent;
	zeqAIDialogueEvent_t event;
	zeqAIDialogueEvent_t observedEvent;
	zeqAIDialogueLanguage_t language;
	zeqAIRoundBreak_t breakType;

	if (
		!bot
		|| !bot->client
		|| clientNum < 0
		|| clientNum >= MAX_CLIENTS
	) {
		return;
	}

	breakType = ZEQ_AI_RoundsGetBreakType();
	if ( breakType != ZEQ_AI_ROUND_BREAK_NONE ) {
		ZEQ_AI_DialogueRunBreakChat(
			bot,
			clientNum,
			breakType
		);
		return;
	}

	/* Los eliminados no generan comentarios durante el combate. */
	if ( !ZEQ_AI_DialogueEntityAlive( bot ) ) {
		return;
	}

	ownTier =
		bot->client->ps.powerLevel[plTierCurrent];

	recovering =
		ZEQ_AI_IsRecovering( bot );

	struggling =
		( bot->client->ps.bitFlags & isStruggling )
			? qtrue
			: qfalse;

	maximumPower =
		bot->client->ps.powerLevel[plMaximum];
	currentHealth =
		bot->client->ps.powerLevel[plHealth];
	critical =
		maximumPower > 0
		&& currentHealth > 0
		&& currentHealth * 100 <= maximumPower * 28;

	target = NULL;
	targetClientNum = -1;
	targetTier = 0;
	targetEntityValid = qfalse;
	targetAlive = qfalse;

	if ( bot->client->ps.lockedTarget > 0 ) {
		targetClientNum =
			bot->client->ps.lockedTarget - 1;

		if (
			targetClientNum >= 0
			&& targetClientNum < MAX_CLIENTS
		) {
			target = &g_entities[targetClientNum];

			targetEntityValid =
				target->inuse
				&& target->client
				&& target->client->pers.connected
					== CON_CONNECTED;

			if ( targetEntityValid ) {
				targetTier =
					target->client->ps.powerLevel[
						plTierCurrent
					];

				targetAlive =
					ZEQ_AI_DialogueEntityAlive(
						target
					);
			}
		}
	}

	observedEventTargetNum = -1;
	observedEvent =
		ZEQ_AI_DialogueObserveBattlefield(
			bot,
			clientNum,
			targetClientNum,
			&observedEventTargetNum
		);

	/*
	 * La primera observacion solo establece una referencia.
	 * De este modo el bot no comenta su forma inicial ni declara
	 * una victoria al aparecer en el mapa.
	 */
	if ( !zeqAIDialogueEventInitialized[clientNum] ) {
		zeqAIDialogueEventInitialized[clientNum] =
			qtrue;

		zeqAIDialogueLastOwnTier[clientNum] =
			ownTier;

		zeqAIDialogueLastTargetClient[clientNum] =
			targetClientNum;

		zeqAIDialogueLastTargetTier[clientNum] =
			targetTier;

		zeqAIDialogueLastTargetAlive[clientNum] =
			targetAlive;

		zeqAIDialogueWasRecovering[clientNum] =
			recovering;

		zeqAIDialogueWasStruggling[clientNum] =
			struggling;

		zeqAIDialogueWasCritical[clientNum] =
			critical;

		return;
	}

	ownTransformationEvent =
		ownTier
			> zeqAIDialogueLastOwnTier[clientNum];

	rivalTransformationEvent = qfalse;
	victoryEvent = qfalse;

	if (
		targetClientNum >= 0
		&& targetEntityValid
		&& targetClientNum
			== zeqAIDialogueLastTargetClient[clientNum]
	) {
		rivalTransformationEvent =
			targetAlive
			&& targetTier
				> zeqAIDialogueLastTargetTier[
					clientNum
				];

		victoryEvent =
			zeqAIDialogueLastTargetAlive[clientNum]
			&& !targetAlive;
	}

	recoveryEvent =
		recovering
		&& !zeqAIDialogueWasRecovering[clientNum];

	struggleStartEvent =
		struggling
		&& !zeqAIDialogueWasStruggling[clientNum];

	struggleEndEvent =
		!struggling
		&& zeqAIDialogueWasStruggling[clientNum];

	criticalEvent =
		critical
		&& !zeqAIDialogueWasCritical[clientNum];

	/*
	 * Actualizar todas las referencias aunque el chat este
	 * ocupado. Los eventos descartados no apareceran tarde.
	 */
	zeqAIDialogueLastOwnTier[clientNum] =
		ownTier;

	zeqAIDialogueLastTargetClient[clientNum] =
		targetClientNum;

	zeqAIDialogueLastTargetTier[clientNum] =
		targetTier;

	zeqAIDialogueLastTargetAlive[clientNum] =
		targetAlive;

	zeqAIDialogueWasRecovering[clientNum] =
		recovering;

	zeqAIDialogueWasStruggling[clientNum] =
		struggling;

	/* Rearmar el aviso solo al recuperar una reserva saludable. */
	if (
		maximumPower > 0
		&& currentHealth * 100 >= maximumPower * 50
	) {
		zeqAIDialogueWasCritical[clientNum] = qfalse;
	} else if ( critical ) {
		zeqAIDialogueWasCritical[clientNum] = qtrue;
	}

	event = ZEQ_AI_DIALOGUE_EVENT_NONE;

	/*
	 * Prioridad: victoria, choque, peligro vital, transformaciones,
	 * recuperacion y finalmente el cierre de un choque.
	 */
	if ( victoryEvent ) {
		event = ZEQ_AI_DIALOGUE_EVENT_VICTORY;
	} else if ( struggleStartEvent ) {
		event = ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_START;
	} else if ( criticalEvent ) {
		event = ZEQ_AI_DIALOGUE_EVENT_CRITICAL;
	} else if ( ownTransformationEvent ) {
		event = ZEQ_AI_DIALOGUE_EVENT_TRANSFORMED;
	} else if ( rivalTransformationEvent ) {
		event =
			ZEQ_AI_DIALOGUE_EVENT_RIVAL_TRANSFORMED;
	} else if ( recoveryEvent ) {
		event = ZEQ_AI_DIALOGUE_EVENT_RECOVERY;
	} else if ( struggleEndEvent ) {
		event = ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_END;
	} else if ( observedEvent != ZEQ_AI_DIALOGUE_EVENT_NONE ) {
		event = observedEvent;
	}

	if ( event == ZEQ_AI_DIALOGUE_EVENT_NONE ) {
		ZEQ_AI_DialogueRunAmbient(
			bot,
			clientNum
		);
		return;
	}

	if (
		(
			event == ZEQ_AI_DIALOGUE_EVENT_ALLY_DOWN
			|| event == ZEQ_AI_DIALOGUE_EVENT_RIVAL_DOWN
			|| event == ZEQ_AI_DIALOGUE_EVENT_WITNESS_TRANSFORM
		)
		&& observedEventTargetNum >= 0
		&& observedEventTargetNum < MAX_CLIENTS
	) {
		targetClientNum = observedEventTargetNum;
		target = &g_entities[targetClientNum];
		targetEntityValid =
			target->inuse
			&& target->client
			&& target->client->pers.connected == CON_CONNECTED;
		targetAlive =
			targetEntityValid
			&& ZEQ_AI_DialogueEntityAlive( target );
	}

	if (
		(
			event == ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_START
			|| event == ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_END
			|| event == ZEQ_AI_DIALOGUE_EVENT_CRITICAL
			|| event == ZEQ_AI_DIALOGUE_EVENT_ALLY_DOWN
			|| event == ZEQ_AI_DIALOGUE_EVENT_RIVAL_DOWN
			|| event == ZEQ_AI_DIALOGUE_EVENT_WITNESS_TRANSFORM
		)
		&& zeqAIDialogueReactiveGlobalUntil > level.time
	) {
		return;
	}

	/* Un suceso real desplaza una charla ambiental aun no pronunciada. */
	if (
		zeqAIDialoguePendingText[clientNum][0]
		&& !Q_stricmpn(
			zeqAIDialoguePendingEvent[clientNum],
			"ambient_",
			8
		)
	) {
		zeqAIDialoguePendingText[clientNum][0] = '\0';
		zeqAIDialoguePendingEvent[clientNum][0] = '\0';
		zeqAIDialoguePendingReplyTarget[clientNum] = -1;
		zeqAIDialogueSpeakTime[clientNum] = 0;
		zeqAIDialogueCooldownUntil[clientNum] = 0;
		zeqAIDialogueExternalRequestId[clientNum] = 0;
	}

	if (
		zeqAIDialoguePendingText[clientNum][0]
		|| zeqAIDialogueCooldownUntil[clientNum]
			> level.time
	) {
		return;
	}

	personality =
		ZEQ_AI_PersonalityGet( bot );

	language =
		zeqAIDialoguePreferredLanguage[clientNum];

	/*
	 * Un comentario dirigido a un jugador humano utiliza siempre
	 * la preferencia persistente de ese jugador.
	 */
	if (
		targetEntityValid
		&& target
		&& !( target->r.svFlags & SVF_BOT )
		&& ZEQ_AI_DialogueGetPlayerLanguage(
			target,
			&language
		)
	) {
		zeqAIDialoguePreferredLanguage[clientNum] =
			language;
	}

	response =
		ZEQ_AI_DialogueEventResponse(
			clientNum,
			personality,
			event,
			language
		);

	Q_strncpyz(
		zeqAIDialoguePendingText[clientNum],
		response,
		sizeof(
			zeqAIDialoguePendingText[clientNum]
		)
	);

	Q_strncpyz(
		zeqAIDialoguePendingEvent[clientNum],
		ZEQ_AI_DialogueEventName( event ),
		sizeof( zeqAIDialoguePendingEvent[clientNum] )
	);

	Q_strncpyz(
		zeqAIDialogueLastText[clientNum],
		response,
		sizeof(
			zeqAIDialogueLastText[clientNum]
		)
	);

	/*
	 * Las transformaciones y el inicio de un choque abren una replica.
	 * Victoria y recuperacion son comentarios de cierre.
	 */
	zeqAIDialoguePendingReplyTarget[clientNum] =
		-1;

	if (
		targetEntityValid
		&& targetAlive
		&& target
		&& ( target->r.svFlags & SVF_BOT )
		&& (
				event
					== ZEQ_AI_DIALOGUE_EVENT_TRANSFORMED
			|| event
					== ZEQ_AI_DIALOGUE_EVENT_RIVAL_TRANSFORMED
			|| event
					== ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_START
			|| event
					== ZEQ_AI_DIALOGUE_EVENT_WITNESS_TRANSFORM
		)
	) {
		zeqAIDialoguePendingReplyTarget[clientNum] =
			targetClientNum;
	}

	variation =
		(
			level.time
			+ clientNum * 191
			+ (int)event * 83
		) % 501;

	delay = 850 + variation;

	if ( personality ) {
		delay +=
			(int)(
				( 1.0f - personality->reaction )
				* 900.0f
			);
	}

	zeqAIDialogueSpeakTime[clientNum] =
		level.time + delay;

	/*
	 * Los comentarios autonomos son menos frecuentes que las
	 * respuestas directas para proteger el canal fiable.
	 */
	zeqAIDialogueCooldownUntil[clientNum] =
		zeqAIDialogueSpeakTime[clientNum]
		+ ZEQ_AI_DIALOGUE_AUTONOMOUS_COOLDOWN;

	if (
		event == ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_START
		|| event == ZEQ_AI_DIALOGUE_EVENT_STRUGGLE_END
		|| event == ZEQ_AI_DIALOGUE_EVENT_CRITICAL
		|| event == ZEQ_AI_DIALOGUE_EVENT_ALLY_DOWN
		|| event == ZEQ_AI_DIALOGUE_EVENT_RIVAL_DOWN
		|| event == ZEQ_AI_DIALOGUE_EVENT_WITNESS_TRANSFORM
	) {
		zeqAIDialogueReactiveGlobalUntil =
			zeqAIDialogueSpeakTime[clientNum] + 5000;
		zeqAIDialogueAmbientGlobalUntil =
			zeqAIDialogueSpeakTime[clientNum] + 9000;
	}

	G_Printf(
		"ZEQ AI DIALOGUE: bot %d programa evento autonomo '%s' en %d ms, idioma %s\n",
		clientNum,
		ZEQ_AI_DialogueEventName( event ),
		delay,
		ZEQ_AI_DialogueLanguageName( language )
	);
}


#include "zeq_ai_social.inc"

void ZEQ_AI_DialogueUltimateAlert(gentity_t *bot) {
    static int nextAlert, nextBotAlert[MAX_CLIENTS];
    static const char *lines[3][2] = {
        {"Seguimos luego. Hay que parar eso.", "Deja el duelo. Busca cobertura!"},
        {"We'll finish this later. We need to stop that.", "Put the fight on hold. Take cover!"},
        {"A gente termina depois. Temos que parar isso.", "Deixa a luta pra depois. Se protege!"}
    };
    int client = bot->s.number;
    zeqAIDialogueLanguage_t language;
    if (level.time < nextAlert || level.time < nextBotAlert[client]
        || zeqAIDialoguePendingText[client][0]) return;
    language = zeqAIDialogueLanguageInitialized[client] ? zeqAIDialoguePreferredLanguage[client]
        : ZEQ_AI_DialogueInitialLanguageForBot(bot);
    nextAlert = level.time+9000;
    nextBotAlert[client] = level.time+26000;
    G_Say(bot,NULL,SAY_ALL,lines[language][rand()%2]);
}

void ZEQ_AI_DialogueRun(
	gentity_t *bot
) {
	gentity_t *replyTarget;
	char spokenEvent[32];
	char spokenText[MAX_SAY_TEXT];
	int clientNum;
	int replyTargetNum;
	zeqAIDialogueLanguage_t language;
	zeqAIRoundBreak_t breakType;

	clientNum =
		ZEQ_AI_DialogueClientIndex( bot );

	breakType = ZEQ_AI_RoundsGetBreakType();

	/*
	 * Fuera del descanso, morir cancela cualquier frase pendiente. Asi un
	 * bot no habla varios segundos despues de haber sido eliminado.
	 */
	if (
		clientNum >= 0
		&& !ZEQ_AI_DialogueEntityAlive( bot )
		&& breakType == ZEQ_AI_ROUND_BREAK_NONE
	) {
		zeqAIDialoguePendingText[clientNum][0] = '\0';
		zeqAIDialoguePendingEvent[clientNum][0] = '\0';
		zeqAIDialogueSpeakTime[clientNum] = 0;
		zeqAIDialoguePendingReplyTarget[clientNum] = -1;
		zeqAIDialogueExternalRequestId[clientNum] = 0;
		return;
	}

	if (
		clientNum >= 0
		&& !zeqAIDialogueLanguageInitialized[
			clientNum
		]
	) {
		zeqAIDialoguePreferredLanguage[clientNum] =
			ZEQ_AI_DialogueInitialLanguageForBot(
				bot
			);

		zeqAIDialogueLanguageInitialized[clientNum] =
			qtrue;

		G_Printf(
			"ZEQ AI LANGUAGE: bot %d inicia en %s\n",
			clientNum,
			ZEQ_AI_DialogueLanguageName(
				zeqAIDialoguePreferredLanguage[
					clientNum
				]
			)
		);
	}

	if ( clientNum >= 0 ) {
		ZEQ_AI_DialogueRefreshInitialLanguage(bot);
		ZEQ_AI_DialogueRunAutonomous(
			bot,
			clientNum
		);
	}

	if (
		clientNum < 0
		|| !zeqAIDialoguePendingText[clientNum][0]
		|| zeqAIDialogueSpeakTime[clientNum]
			> level.time
	) {
		return;
	}

	replyTargetNum =
		zeqAIDialoguePendingReplyTarget[clientNum];

	language =
		zeqAIDialoguePreferredLanguage[clientNum];

	Q_strncpyz(
		spokenEvent,
		zeqAIDialoguePendingEvent[clientNum][0]
			? zeqAIDialoguePendingEvent[clientNum]
			: "autonomous",
		sizeof( spokenEvent )
	);

	Q_strncpyz(
		spokenText,
		zeqAIDialoguePendingText[clientNum],
		sizeof( spokenText )
	);

	G_Say(
		bot,
		NULL,
		SAY_ALL,
		spokenText
	);

	ZEQ_AI_DialogueRememberBotSpeech(
		bot,
		spokenText
	);

	zeqAIDialoguePendingText[clientNum][0] = '\0';
	zeqAIDialoguePendingEvent[clientNum][0] = '\0';
	zeqAIDialogueSpeakTime[clientNum] = 0;
	zeqAIDialoguePendingReplyTarget[clientNum] =
		-1;
	zeqAIDialogueExternalRequestId[clientNum] = 0;

	if (
		replyTargetNum >= 0
		&& replyTargetNum < MAX_CLIENTS
	) {
		replyTarget = &g_entities[replyTargetNum];

		ZEQ_AI_DialogueScheduleBotReply(
			bot,
			replyTarget,
			language,
			spokenEvent,
			spokenText
		);
	}
}


void ZEQ_AI_DialogueClear(
	gentity_t *bot
) {
	int clientNum;
	int observedNum;

	clientNum =
		ZEQ_AI_DialogueClientIndex( bot );

	if ( clientNum < 0 ) {
		return;
	}

	zeqAIDialoguePendingText[clientNum][0] = '\0';
	zeqAIDialogueLastText[clientNum][0] = '\0';
	zeqAIDialogueSpeakTime[clientNum] = 0;
	zeqAIDialogueCooldownUntil[clientNum] = 0;
	zeqAIDialogueHelpCooldownUntil[clientNum] = 0;
	zeqAIDialoguePreferredLanguage[clientNum] =
		ZEQ_AI_DIALOGUE_LANGUAGE_SPANISH;
	zeqAIDialogueLanguageInitialized[clientNum] =
		qfalse;
	zeqAIDialogueEventInitialized[clientNum] =
		qfalse;
	zeqAIDialogueLastOwnTier[clientNum] = 0;
	zeqAIDialogueLastTargetClient[clientNum] = -1;
	zeqAIDialogueLastTargetTier[clientNum] = 0;
	zeqAIDialogueLastTargetAlive[clientNum] =
		qfalse;
	zeqAIDialogueWasRecovering[clientNum] =
		qfalse;
	zeqAIDialogueWasStruggling[clientNum] =
		qfalse;
	zeqAIDialogueWasCritical[clientNum] =
		qfalse;
	zeqAIDialogueRequestedTarget[clientNum] = -1;
	zeqAIDialogueRequestedTargetUntil[clientNum] = 0;
	zeqAIDialoguePendingReplyTarget[clientNum] = -1;
	zeqAIDialoguePendingEvent[clientNum][0] = '\0';
	zeqAIDialogueExternalRequestId[clientNum] = 0;
	zeqAIDialogueLastHeardSpeaker[clientNum] = -1;
	zeqAIDialogueLastHeardTime[clientNum] = 0;
	zeqAIDialogueLastHeardText[clientNum][0] = '\0';
	zeqAIDialogueNextAmbientTime[clientNum] = 0;
	zeqAIDialogueLastAmbientTopic[clientNum] = -1;
	for ( observedNum = 0; observedNum < MAX_CLIENTS; observedNum++ ) {
		zeqAIDialogueObservedInitialized[clientNum][observedNum] =
			qfalse;
		zeqAIDialogueObservedAlive[clientNum][observedNum] =
			qfalse;
		zeqAIDialogueObservedTier[clientNum][observedNum] = 0;
	}
	zeqAIDialogueOrder[clientNum] =
		ZEQ_AI_DIALOGUE_ORDER_NONE;
	zeqAIDialogueOrderIssuer[clientNum] = -1;
	zeqAIDialogueOrderUntil[clientNum] = 0;
}

void ZEQ_AI_DialogueTruceAlert(gentity_t *bot) {
    static const char *lines[]={
        "Tregua. Ese rival es mas peligroso. Vamos juntos.",
        "Truce. That fighter is more dangerous. Together!",
        "Tregua. Aquele lutador e mais perigoso. Vamos juntos."
    };
    int n=bot->s.number;
    zeqAIDialogueLanguage_t language=zeqAIDialogueLanguageInitialized[n]
        ? zeqAIDialoguePreferredLanguage[n] : ZEQ_AI_DialogueInitialLanguageForBot(bot);
    G_Say(bot,NULL,SAY_ALL,lines[language]);
}
