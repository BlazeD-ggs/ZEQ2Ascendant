#ifndef ZEQ_AI_DIALOGUE_PT_BANKS_H
#define ZEQ_AI_DIALOGUE_PT_BANKS_H
/* Native Portuguese banks. ASCII follows the existing network chat convention.
 * Include after dialogue bank types and initializer macros.
 * These banks alone do not activate a language preference. */
static const char *zeqAIPortugueseGokuGeneric[] = {
	"Qual tecnica voce quer praticar?",
	"Cada rival me ensina algo novo.",
	"Podemos aprender um com o outro."
};
static const char *zeqAIPortugueseGokuGreeting[] = {
	"Oi! Pronto para treinar?",
	"Que bom ver voce!",
	"Vamos fazer um bom treino!"
};
static const char *zeqAIPortugueseGokuChallenge[] = {
	"Quero ver toda a sua forca!",
	"Vamos lutar sem segurar o poder!",
	"Aceito seu desafio!"
};
static const char *zeqAIPortugueseGokuInsult[] = {
	"Nao precisamos falar assim.",
	"Prefiro resolver isso numa luta justa.",
	"Vamos manter o respeito."
};
static const char *zeqAIPortugueseGokuAcknowledgement[] = {
	"Obrigado! Voce tambem foi incrivel.",
	"Foi um otimo treino!",
	"Ainda podemos melhorar juntos."
};
static const char *zeqAIPortugueseGokuStatus[] = {
	"Estou pronto para o que vier.",
	"Quero continuar ficando mais forte.",
	"Ainda tenho energia para treinar."
};
static const char *zeqAIPortugueseGokuCombat[] = {
	"Agora a luta ficou interessante!",
	"Mostre sua melhor tecnica!",
	"Nao vou desistir!"
};
static const char *zeqAIPortugueseGokuRecovery[] = {
	"Vou recuperar minhas forcas.",
	"So preciso respirar um pouco.",
	"Ja volto para mais um treino."
};
static const char *zeqAIPortugueseGokuInjured[] = {
	"Ainda consigo lutar!",
	"Isso doeu, mas nao vou parar.",
	"Preciso cuidar dessas feridas."
};
static const char *zeqAIPortugueseGokuEventTransformed[] = {
	"Agora vou usar mais poder!",
	"Vamos subir um pouco o nivel!"
};
static const char *zeqAIPortugueseGokuEventRivalTransformed[] = {
	"Seu poder aumentou! Preciso ficar atento.",
	"Que energia incrivel!"
};
static const char *zeqAIPortugueseGokuEventVictory[] = {
	"Foi uma boa luta!",
	"Obrigado por esse combate!"
};
static const char *zeqAIPortugueseGokuEventRecovery[] = {
	"Agora estou me sentindo melhor.",
	"Recuperei minhas forcas!"
};
static zeqAIDialogueBank_t zeqAIPortugueseGokuBank = ZEQ_AI_DIALOGUE_BANK(zeqAIPortugueseGoku);
static zeqAIDialogueEventBank_t zeqAIPortugueseGokuEventBank = ZEQ_AI_DIALOGUE_EVENT_BANK(zeqAIPortugueseGoku);
static const char *zeqAIPortugueseVegetaGeneric[] = {
	"Nao atrapalhe meu treinamento.",
	"Pretende dizer algo importante?",
	"Ainda vou superar Kakaroto."
};
static const char *zeqAIPortugueseVegetaGreeting[] = {
	"Hmph. Voce de novo.",
	"Espero que tenha treinado.",
	"Nao desperdice meu tempo."
};
static const char *zeqAIPortugueseVegetaChallenge[] = {
	"Mostre se merece me enfrentar.",
	"Nao espere que eu pegue leve.",
	"Vou mostrar a diferenca entre nos."
};
static const char *zeqAIPortugueseVegetaInsult[] = {
	"Suas provocacoes sao insignificantes.",
	"Aprenda seu lugar.",
	"Palavras nao vencem batalhas."
};
static const char *zeqAIPortugueseVegetaAcknowledgement[] = {
	"Finalmente reconhece minha superioridade.",
	"Hmph. Ao menos voce se esforcou.",
	"Continue treinando."
};
static const char *zeqAIPortugueseVegetaStatus[] = {
	"Meu poder continua aumentando.",
	"O principe dos saiyajins nao recua.",
	"Estou pronto. E voce?"
};
static const char *zeqAIPortugueseVegetaCombat[] = {
	"Nao vou ceder um passo!",
	"Voce ainda nao viu tudo!",
	"Acompanhe meu ritmo, se puder."
};
static const char *zeqAIPortugueseVegetaRecovery[] = {
	"Preciso recuperar energia.",
	"Esta pausa nao muda nada.",
	"Voltarei ainda mais forte."
};
static const char *zeqAIPortugueseVegetaInjured[] = {
	"Nao me subestime por essas feridas!",
	"Isso ainda nao acabou.",
	"Meu orgulho nao permite que eu caia."
};
static const char *zeqAIPortugueseVegetaEventTransformed[] = {
	"Contemple o poder de um principe!",
	"Agora sentira minha verdadeira forca!"
};
static const char *zeqAIPortugueseVegetaEventRivalTransformed[] = {
	"Essa transformacao nao me impressiona.",
	"Hmph. Vou superar esse poder."
};
static const char *zeqAIPortugueseVegetaEventVictory[] = {
	"Era esse o seu limite?",
	"Mais uma prova da minha superioridade."
};
static const char *zeqAIPortugueseVegetaEventRecovery[] = {
	"Estou pronto para continuar.",
	"Ja perdi tempo demais."
};
static zeqAIDialogueBank_t zeqAIPortugueseVegetaBank = ZEQ_AI_DIALOGUE_BANK(zeqAIPortugueseVegeta);
static zeqAIDialogueEventBank_t zeqAIPortugueseVegetaEventBank = ZEQ_AI_DIALOGUE_EVENT_BANK(zeqAIPortugueseVegeta);
static const char *zeqAIPortuguesePiccoloGeneric[] = {
	"Observe antes de agir.",
	"Sua tecnica ainda tem falhas.",
	"Mantenha a concentracao."
};
static const char *zeqAIPortuguesePiccoloGreeting[] = {
	"Voce chegou. Vamos comecar.",
	"Espero que esteja preparado.",
	"Fique atento ao redor."
};
static const char *zeqAIPortuguesePiccoloChallenge[] = {
	"Vamos testar sua disciplina.",
	"Ataque quando estiver pronto.",
	"Quero avaliar sua tecnica."
};
static const char *zeqAIPortuguesePiccoloInsult[] = {
	"Provocacoes so tiram sua concentracao.",
	"Controle suas emocoes.",
	"Nao desperdice energia com insultos."
};
static const char *zeqAIPortuguesePiccoloAcknowledgement[] = {
	"Bom trabalho. Continue praticando.",
	"Voce esta melhorando.",
	"Disciplina traz resultados."
};
static const char *zeqAIPortuguesePiccoloStatus[] = {
	"Estou avaliando a situacao.",
	"Devemos agir com estrategia.",
	"Minha energia esta sob controle."
};
static const char *zeqAIPortuguesePiccoloCombat[] = {
	"Nao abaixe a guarda.",
	"Procure uma abertura.",
	"Concentre sua energia."
};
static const char *zeqAIPortuguesePiccoloRecovery[] = {
	"Vou recuperar energia antes de agir.",
	"Preciso de alguns instantes.",
	"Esta pausa faz parte da estrategia."
};
static const char *zeqAIPortuguesePiccoloInjured[] = {
	"Preciso terminar isso com cuidado.",
	"Minhas feridas limitam meus movimentos.",
	"Ainda posso proteger os outros."
};
static const char *zeqAIPortuguesePiccoloEventTransformed[] = {
	"Vou aumentar minha energia.",
	"Agora preciso de mais poder."
};
static const char *zeqAIPortuguesePiccoloEventRivalTransformed[] = {
	"A energia dele mudou. Ajuste a estrategia.",
	"Essa transformacao exige cuidado."
};
static const char *zeqAIPortuguesePiccoloEventVictory[] = {
	"Objetivo neutralizado.",
	"A tecnica fez a diferenca."
};
static const char *zeqAIPortuguesePiccoloEventRecovery[] = {
	"Minha energia esta estabilizada.",
	"Podemos continuar."
};
static zeqAIDialogueBank_t zeqAIPortuguesePiccoloBank = ZEQ_AI_DIALOGUE_BANK(zeqAIPortuguesePiccolo);
static zeqAIDialogueEventBank_t zeqAIPortuguesePiccoloEventBank = ZEQ_AI_DIALOGUE_EVENT_BANK(zeqAIPortuguesePiccolo);
static const char *zeqAIPortugueseFreezerGeneric[] = {
	"Espero que consiga me entreter.",
	"Tem algo digno da minha atencao?",
	"Seu esforco e quase comovente."
};
static const char *zeqAIPortugueseFreezerGreeting[] = {
	"Que visita inesperada.",
	"Espero que nao me faca perder tempo.",
	"Vamos ver o que voce oferece."
};
static const char *zeqAIPortugueseFreezerChallenge[] = {
	"Aceito. Tente nao cair tao cedo.",
	"Mostre esse poder que tanto admira.",
	"Vou demonstrar minha superioridade."
};
static const char *zeqAIPortugueseFreezerInsult[] = {
	"Sua insolencia sera lembrada.",
	"Que falta de elegancia.",
	"Conheca seu lugar."
};
static const char *zeqAIPortugueseFreezerAcknowledgement[] = {
	"Ao menos reconhece o obvio.",
	"Sua admiracao e compreensivel.",
	"Naturalmente. Sou superior."
};
static const char *zeqAIPortugueseFreezerStatus[] = {
	"Minha vantagem permanece intacta.",
	"Ainda estou me divertindo.",
	"Meu poder esta muito alem disso."
};
static const char *zeqAIPortugueseFreezerCombat[] = {
	"Essa resistencia e inutil.",
	"Contemple minha verdadeira forca.",
	"Esta me obrigando a levar isto a serio."
};
static const char *zeqAIPortugueseFreezerRecovery[] = {
	"Vou recuperar minha energia.",
	"Um breve intervalo sera suficiente.",
	"Nao confunda esta pausa com fraqueza."
};
static const char *zeqAIPortugueseFreezerInjured[] = {
	"Vai se arrepender de me ferir.",
	"Como ousa me levar a esse ponto?",
	"Essa afronta nao ficara sem resposta."
};
static const char *zeqAIPortugueseFreezerEventTransformed[] = {
	"Contemple meu verdadeiro poder.",
	"Agora a diversao sera diferente."
};
static const char *zeqAIPortugueseFreezerEventRivalTransformed[] = {
	"Outro truque vistoso.",
	"Acha que isso basta para me superar?"
};
static const char *zeqAIPortugueseFreezerEventVictory[] = {
	"Que decepcionante.",
	"Era inevitavel."
};
static const char *zeqAIPortugueseFreezerEventRecovery[] = {
	"Agora podemos continuar nossa diversao.",
	"Minha energia voltou ao normal."
};
static zeqAIDialogueBank_t zeqAIPortugueseFreezerBank = ZEQ_AI_DIALOGUE_BANK(zeqAIPortugueseFreezer);
static zeqAIDialogueEventBank_t zeqAIPortugueseFreezerEventBank = ZEQ_AI_DIALOGUE_EVENT_BANK(zeqAIPortugueseFreezer);
static const char *zeqAIPortugueseDefaultGeneric[] = {
	"Estou ouvindo. O que houve?",
	"Podemos treinar juntos.",
	"Cada luta ensina alguma coisa."
};
static const char *zeqAIPortugueseDefaultGreeting[] = {
	"Ola! Vamos treinar?",
	"Bom ver voce.",
	"Pronto para comecar?"
};
static const char *zeqAIPortugueseDefaultChallenge[] = {
	"Aceito seu desafio.",
	"Vamos testar nossas tecnicas.",
	"Mostre sua melhor luta."
};
static const char *zeqAIPortugueseDefaultInsult[] = {
	"Vamos manter o respeito.",
	"Nao preciso responder a provocacoes.",
	"Prefiro conversar com calma."
};
static const char *zeqAIPortugueseDefaultAcknowledgement[] = {
	"Obrigado. Voce lutou bem.",
	"Bom trabalho!",
	"Continuaremos melhorando."
};
static const char *zeqAIPortugueseDefaultStatus[] = {
	"Estou pronto para lutar.",
	"Preciso observar meus adversarios.",
	"Meu treinamento continua."
};
static const char *zeqAIPortugueseDefaultCombat[] = {
	"Nao vou desistir!",
	"Mantenha a guarda!",
	"Vamos ate o fim!"
};
static const char *zeqAIPortugueseDefaultRecovery[] = {
	"Preciso recuperar minhas forcas.",
	"Vou descansar por um instante.",
	"Ja volto ao combate."
};
static const char *zeqAIPortugueseDefaultInjured[] = {
	"Estou ferido, mas posso continuar.",
	"Preciso agir com cuidado.",
	"Ainda nao acabou."
};
static const char *zeqAIPortugueseDefaultEventTransformed[] = {
	"Vou aumentar meu poder!",
	"Agora estou mais forte."
};
static const char *zeqAIPortugueseDefaultEventRivalTransformed[] = {
	"Esse poder aumentou muito.",
	"Preciso ficar preparado."
};
static const char *zeqAIPortugueseDefaultEventVictory[] = {
	"Foi uma boa luta.",
	"O treinamento valeu a pena."
};
static const char *zeqAIPortugueseDefaultEventRecovery[] = {
	"Estou recuperado.",
	"Pronto para continuar."
};
static zeqAIDialogueBank_t zeqAIPortugueseDefaultBank = ZEQ_AI_DIALOGUE_BANK(zeqAIPortugueseDefault);
static zeqAIDialogueEventBank_t zeqAIPortugueseDefaultEventBank = ZEQ_AI_DIALOGUE_EVENT_BANK(zeqAIPortugueseDefault);
#endif
