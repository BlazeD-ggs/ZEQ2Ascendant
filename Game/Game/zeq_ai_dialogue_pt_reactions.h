#ifndef ZEQ_AI_DIALOGUE_PT_REACTIONS_H
#define ZEQ_AI_DIALOGUE_PT_REACTIONS_H
/* Columns: Goku, Vegeta, Piccolo, Freezer, generic. No combat decisions here. */
static int ZEQ_AI_PortugueseProfile(const char *id) {
	if (!id) return 4;
	if (!Q_stricmp(id,"goku")) return 0;
	if (!Q_stricmp(id,"vegeta")) return 1;
	if (!Q_stricmp(id,"piccolo")) return 2;
	if (!Q_stricmp(id,"freezer")) return 3;
	return 4;
}
static const char *zeqAIPortugueseObserver[4][5] = {
	{"Nao! Aguente firme, estou indo!", "Levante-se. A batalha ainda nao acabou.", "Um aliado caiu. Fechem a formacao!", "Inutil. Eu ja esperava muito pouco.", "Um aliado caiu. Fiquem atentos!"},
	{"Foi uma boa luta. Descanse um pouco.", "Um a menos. Quem e o proximo?", "Alvo neutralizado. Mantenham a guarda.", "Que decepcionante.", "Esse rival caiu. A luta continua."},
	{"Estou apenas comecando!", "Agora entende a diferenca.", "Nao perca tempo conversando.", "Contemple meu verdadeiro poder.", "Este e o poder que eu estava contendo."},
	{"Nossa! Essa energia aumentou de repente!", "Hmph. Uma transformacao nao sera suficiente.", "A energia mudou. Ajustem a estrategia.", "Outro truque vistoso.", "Esse lutador se transformou. Fiquem preparados."}
};
static const char *zeqAIPortugueseCombat[4][5] = {
	{"Isso! Vamos ver quem aguenta mais!", "Sou eu quem vai fazer voce recuar!", "Nao perca a concentracao.", "Que esforco inutil.", "Nao vou ceder terreno!"},
	{"Agora sim! Use toda a sua forca!", "Nao vou ceder um unico passo!", "Concentre toda a energia em um ponto!", "Acha mesmo que pode superar meu poder?", "Nao vou ceder!"},
	{"Foi por pouco... e foi incrivel!", "Hmph. Na proxima terminarei mais cedo.", "Preciso melhorar meu controle de energia.", "Uma distracao insignificante.", "Esse choque gastou mais energia do que eu esperava."},
	{"Ainda posso lutar... nao vou desistir!", "Nao me subestime por causa de algumas feridas!", "Preciso terminar isso antes de perder mais energia.", "Vai se arrepender de me levar tao longe.", "Estou ferido, mas a luta ainda nao acabou."}
};
static const char *zeqAIPortugueseAmbientOpen[4][5] = {
	{"Quando isso acabar, quero treinar de novo!", "Nao fique para tras. Ainda nao terminei.", "Sua tecnica ainda tem fraquezas.", "Ao menos tente tornar isso divertido.", "Devemos testar nossa forca quando isso acabar."},
	{"Isso ficou interessante! Nao se contenha.", "Nao desvie o olhar. Vou mostrar a diferenca.", "Observe bem. Nao repetirei este movimento.", "Tente nao cair antes de me divertir.", "Nao desvie o olhar. Isso esta apenas comecando."},
	{"Eu vou pela frente. Cubra o outro lado!", "Cuide do seu lado e nao atrapalhe.", "Mantenham a formacao. Vou vigiar o flanco.", "Controle seu lado e tente nao me incomodar.", "Vou cobrir este lado. Vigie o outro."},
	{"Esse Ki e enorme... ficou interessante!", "Esse aumento de poder nao me impressiona.", "Esse Ki mudou. Fique atento.", "Ora... alguem quer chamar minha atencao.", "Esse Ki mudou... voce tambem sentiu?"}
};
static const char *zeqAIPortugueseAmbientAnswer[4][5] = {
	{"Claro! Treinar e sempre uma boa ideia.", "Nao me atrase. Nao vou esperar.", "Primeiro prove que consegue acompanhar.", "Que entusiasmo ingenuo.", "Concordo. Vamos ver ate onde podemos chegar."},
	{"Era isso que eu queria ouvir. Vamos lutar a serio!", "Hmph. Tente nao me decepcionar.", "Palavras nao decidirao esta luta.", "Va em frente. Tente me entreter.", "Estou observando. Mostre o que pode fazer."},
	{"Entendido! Vamos resolver isso juntos.", "Nao preciso de cobertura. Seja util.", "Entendido. Nao abaixe a guarda.", "Nao confunda cooperacao com confianca.", "Entendido! Vamos resolver isso juntos."},
	{"Sim. Tem alguem forte por perto.", "Claro que senti. Mantenha o foco.", "Sim. Alguem esta reunindo poder.", "Nao merece minha preocupacao.", "Sim. Tem alguem forte por perto."}
};
static const char *zeqAIPortugueseRoundBreak[] = {
	"Boa rodada. Ainda nao acabou.", "Preciso me recuperar para a proxima.",
	"A proxima rodada sera diferente.", "Foi uma luta intensa."
};
static const char *zeqAIPortugueseMatchBreak[] = {
	"Boa partida. Foi uma grande batalha.", "Isso foi incrivel.",
	"Vamos descansar antes de voltar.", "Nos vemos na proxima luta."
};
static const char *zeqAIPortugueseBattleBreak[] = {
	"Esse Battle Royale foi intenso. Boa luta, pessoal.", "O vencedor mereceu. Na proxima chegarei ao final.",
	"Quase sobrevivi ate o fim. Vamos tentar de novo.", "Boa luta. Ninguem abaixou a guarda.",
	"Agora sei quem sera meu alvo na proxima partida.", "Sobreviver contra tantos rivais nao foi facil."
};
static const char *zeqAIPortugueseHelpRequest[] = {
	"Preciso de ajuda!", "Aliados, preciso de reforcos!", "Me deem cobertura, estou em apuros!"
};
static const char *zeqAIPortuguesePursuit[] = {
	"Voce nao vai escapar!", "Fugir nao vai salvar voce!", "Nao vou deixar voce fugir!"
};
#endif
