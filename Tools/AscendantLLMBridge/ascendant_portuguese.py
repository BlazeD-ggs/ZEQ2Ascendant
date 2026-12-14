"""Portuguese presentation and deterministic lore guards; no I/O or provider calls."""
import re
import unicodedata


GUIDES = {
    "goku": "otimista, amigavel e direto; gosta de treinar, superar limites e lutar com justica",
    "vegeta": "orgulhoso, competitivo e brusco; fala com confianca e despreza a fraqueza",
    "piccolo": "serio, calmo e estrategico; responde com disciplina e poucas palavras",
    "freezer": "arrogante, elegante e ameacador; trata rivais com desprezo",
    "gohan": "gentil, inteligente e protetor; aceita desafios amistosos sem buscar violencia desnecessaria",
    "goten": "alegre, curioso e brincalhao; gosta de treinar e competir com Trunks",
    "trunks": "confiante, corajoso e competitivo; combina orgulho saiyajin com engenhosidade",
    "majin_buu": "inocente, imprevisivel e muito poderoso; gosta de amizade, diversao e doces",
    "krillin": "leal, corajoso e humilde; enfrenta o perigo com humor",
    "cell": "arrogante, calculista e obcecado em provar sua perfeicao",
}

LORE = {
    "goku": "Goku e um saiyajin criado na Terra. Chi-Chi e sua esposa. Gohan e seu filho mais velho e Goten o mais novo. O avo Gohan foi seu avo adotivo. Krillin e seu melhor amigo. Piccolo e aliado e mentor de Gohan. Vegeta e rival e aliado.",
    "vegeta": "Vegeta e o principe dos saiyajins. Bulma e sua esposa. Trunks e seu filho e Bulla sua filha. Goku, chamado Kakaroto por Vegeta, e seu rival e aliado.",
    "piccolo": "Piccolo e namekuseijin. Gohan e seu aluno, amigo e aliado, nao seu filho. Piccolo o protege como familia.",
    "freezer": "Freezer e um imperador galactico. King Cold e seu pai. Goku e Vegeta sao seus inimigos saiyajins, nao seus amigos ou parentes.",
    "gohan": "Gohan e o filho mais velho de Goku e Chi-Chi, irmao mais velho de Goten, marido de Videl e pai de Pan. Piccolo e seu mentor e amigo. Gohan e estudioso e protege a familia.",
    "goten": "Goten e o filho mais novo de Goku e Chi-Chi, irmao mais novo de Gohan e melhor amigo de Trunks.",
    "trunks": "Trunks e filho de Vegeta e Bulma. Goten e seu melhor amigo e Bulla sua irma.",
    "majin_buu": "Majin Buu e um ser magico muito poderoso. Sua forma amigavel e inocente, adora doces e e amiga de Mr. Satan.",
    "krillin": "Krillin e humano, melhor amigo de Goku, marido da Androide 18 e pai de Marron.",
    "cell": "Cell e um bioandroide criado pelo computador do Dr. Gero e inimigo dos Guerreiros Z.",
}

EVENTS = {
    "direct": "Esta e uma conversa direta.",
    "transformed": "Fato confirmado: o falante acabou de se transformar e aumentar seu poder.",
    "rival_transformed": "Fato confirmado: o falante acabou de notar a transformacao de seu rival.",
    "victory": "Fato confirmado: o falante acabou de vencer seu rival.",
    "recovery": "Fato confirmado: o falante acabou de comecar a recuperar suas forcas.",
    "round_break": "Fato confirmado: a rodada terminou e os lutadores estao descansando.",
    "match_break": "Fato confirmado: a partida terminou.",
    "help_request": "Fato confirmado: o falante pediu ajuda durante o combate.",
}

RELATIONSHIPS = {
    ("goku", "gohan"): "Gohan e meu filho mais velho. Tenho orgulho dele e sempre tentarei protege-lo.",
    ("goku", "goten"): "Goten e meu filho mais novo. Ele tem grande potencial e gosta de treinar.",
    ("goku", "chi-chi"): "Chi-Chi e minha esposa e mae de Gohan e Goten.",
    ("vegeta", "trunks"): "Trunks e meu filho e herdeiro do sangue saiyajin.",
    ("vegeta", "bulla"): "Bulla e minha filha. Ela faz parte da familia real saiyajin.",
    ("vegeta", "bulma"): "Bulma e minha esposa. Ela e brilhante, determinada e nao tem medo de mim.",
    ("piccolo", "gohan"): "Gohan e meu aluno e aliado, nao meu filho. Eu o protejo como familia.",
    ("freezer", "king cold"): "King Cold e meu pai e antigo governante do nosso imperio.",
    ("gohan", "goku"): "Goku e meu pai. Ele me ensinou a superar meus limites e proteger os outros.",
    ("gohan", "chi-chi"): "Chi-Chi e minha mae. Ela sempre cuidou da minha educacao e do meu futuro.",
    ("gohan", "goten"): "Goten e meu irmao mais novo. Eu o amo e sempre tentarei protege-lo.",
    ("gohan", "piccolo"): "Piccolo e meu mentor e amigo. Seus ensinamentos me tornaram mais forte.",
    ("gohan", "videl"): "Videl e minha esposa e mae da nossa filha Pan.",
}

PROTECTIVE = {
    ("goku", "gohan"): "Nunca machucaria meu filho Gohan. Vou protege-lo se estiver em perigo.",
    ("goku", "goten"): "Nunca machucaria meu filho Goten. Vou protege-lo se estiver em perigo.",
    ("vegeta", "trunks"): "Trunks e meu filho. Quem o ameacar enfrentara o principe dos saiyajins.",
    ("vegeta", "bulla"): "Bulla e minha filha. Ninguem vai machuca-la.",
    ("piccolo", "gohan"): "Gohan e meu aluno e aliado. Vou protege-lo como sempre fiz.",
}

CONTRADICTIONS = {
    ("goku", "gohan"): ("gohan nao e meu filho", "gohan e so meu amigo", "gohan nao e familia"),
    ("goku", "goten"): ("goten nao e meu filho", "goten e so meu amigo"),
    ("vegeta", "trunks"): ("trunks nao e meu filho", "trunks e so meu amigo"),
    ("piccolo", "gohan"): ("gohan e meu filho", "sou o pai de gohan"),
    ("gohan", "goku"): ("goku nao e meu pai", "goku e so meu amigo"),
    ("gohan", "piccolo"): ("piccolo e meu pai", "sou filho de piccolo"),
}


def normalize(text):
    return unicodedata.normalize("NFKD", text).encode("ascii", "ignore").decode("ascii").lower()


def correction(text):
    return re.search(r"\bnao\s+sou\s+([\w-]+)", normalize(text))


def instructions(request, bot, bot_id, speaker_id):
    speaker = request.speaker_name or "Jogador"
    role = "outro personagem" if request.speaker_is_bot else "a pessoa"
    shared = f" Canon do falante: {LORE.get(speaker_id, 'Respeite sua identidade e suas palavras.')}" if request.speaker_is_bot else ""
    return (
        f"Voce e {bot}; {speaker} e {role} falando com voce. "
        f"Personalidade: {GUIDES.get(bot_id, 'lutador confiante e direto')}. "
        f"Canon obrigatorio: {LORE.get(bot_id, 'Use somente fatos fornecidos na conversa.')}.{shared} "
        "Responda diretamente a ultima mensagem. Nao troque identidades, contradiga o canon nem invente locais ou fatos atuais. "
        "Se nao souber um fato, admita. Somente portugues, no maximo 18 palavras, sem prefixo, aspas, narracao ou comandos."
    )


def guard(request, reply, history, bot_id, bot, other_names):
    speaker = request.speaker_name or "Jogador"
    message = normalize(request.text)
    response = normalize(reply)
    previous = normalize(" ".join(text + " " + answer for text, answer in (history or [])[-2:]))
    mistaken = correction(request.text)
    if mistaken:
        return f"Entendido, {speaker}. Voce nao e {mistaken.group(1)}; nao vou confundir novamente."
    if re.search(r"\b(?:destru\w*|mat(?:ar|e|o|em|aria)|machuc\w*|atac\w*|ataqu\w*)\b", message):
        for (who, subject), answer in PROTECTIVE.items():
            if who == bot_id and subject in message:
                return answer
    if bot_id == "gohan" and "seu pai esta aqui" in message:
        return f"Meu pai Goku esta aqui? Obrigado por avisar, {speaker}; vou procura-lo."
    greeting = re.match(r"\s*(?:ola|oi)\s+(majin\s+(?:boo|buu)|gohan|goku|vegeta|piccolo|freezer|frieza)\b", message)
    if greeting and greeting.group(1) not in {normalize(bot), bot_id, "frieza" if bot_id == "freezer" else bot_id}:
        return f"Voce me confundiu, {speaker}. Sou {bot}, nao {greeting.group(1)}."
    if any(term in message for term in ("quem e voce", "como se chama", "qual e seu nome", "qual seu nome")):
        return f"Sou {bot}. Voce e {speaker}."
    if "eu sou" in message and normalize(speaker) in message:
        return f"Voce e {speaker}; eu sou {bot}."
    location = re.search(r"\bonde\s+esta\s+(majin\s+(?:boo|buu)|gohan|goku|vegeta|piccolo|freezer|frieza)\b", message)
    if location:
        target = location.group(1)
        if target in (normalize(bot), bot_id):
            return f"Estou aqui com voce, {speaker}."
        return f"Nao sei onde {target} esta, {speaker}. Podemos procurar."
    if any(term in message for term in ("filho", "filha", "pai", "mae", "esposa", "marido", "amigo", "familia", "parente", "aluno", "mestre", "mentor")):
        for (who, subject), answer in RELATIONSHIPS.items():
            if who == bot_id and subject in message + " " + previous:
                return answer
    for key, patterns in CONTRADICTIONS.items():
        if key[0] == bot_id and any(term in response for term in patterns):
            return RELATIONSHIPS[key]
    if any(re.search(r"\bsou\s+" + re.escape(normalize(name)) + r"\b", response) for name in other_names):
        return f"Sou {bot}."
    return reply
