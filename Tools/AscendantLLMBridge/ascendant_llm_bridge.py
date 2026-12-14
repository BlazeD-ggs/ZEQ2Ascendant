#!/usr/bin/env python3
"""Puente externo y opcional para el dialogo LLM de ZEQ2: Ascendant.

El juego solo escribe solicitudes estructuradas en su registro. Este proceso
las lee, consulta OpenAI u Ollama local y devuelve la linea de chat al servidor
mediante RCON. Las claves nunca entran en game.qvm.
"""

from __future__ import annotations

import argparse
import getpass
import json
import os
import re
import socket
import sys
import time
import unicodedata
import urllib.error
import urllib.request
from dataclasses import dataclass
from pathlib import Path
import ascendant_portuguese as portuguese


REQUEST_PREFIX = "ASC_LLM_REQUEST "
KEY_VALUE_RE = re.compile(r"([a-z_]+)=([^\s]*)")

CHARACTER_GUIDES = {
    "goku": "optimista, amistoso, directo; disfruta entrenar, superarse y tener combates justos",
    "vegeta": "orgulloso, competitivo y brusco; habla con seguridad y desprecia la debilidad",
    "piccolo": "serio, calmado y estrategico; da respuestas breves y disciplinadas",
    "freezer": "arrogante, elegante y amenazante; trata a los rivales con desprecio",
    "gohan": "amable, inteligente y protector; responde desafios con confianza y acepta combates amistosos, sin buscar violencia innecesaria",
    "goten": "alegre, curioso y jugueton; disfruta entrenar y competir con Trunks",
    "trunks": "seguro, valiente y competitivo; combina orgullo saiyajin con ingenio",
    "majin_buu": "inocente, impredecible y muy poderoso; aprecia la amistad, la diversion y los dulces",
    "krillin": "leal, valiente y humilde; usa humor para afrontar el peligro",
    "cell": "arrogante, calculador y obsesionado con demostrar su perfeccion",
}

CHARACTER_GUIDES_EN = {
    "goku": "optimistic, friendly and direct; loves training, self-improvement and fair fights",
    "vegeta": "proud, competitive and blunt; speaks confidently and despises weakness",
    "piccolo": "serious, calm and strategic; gives concise and disciplined answers",
    "freezer": "arrogant, elegant and threatening; treats rivals with contempt",
    "gohan": "kind, intelligent and protective; answers challenges confidently and accepts friendly fights without seeking needless violence",
    "goten": "cheerful, curious and playful; enjoys training and competing with Trunks",
    "trunks": "confident, brave and competitive; combines Saiyan pride with ingenuity",
    "majin_buu": "innocent, unpredictable and extremely powerful; values friendship, fun and sweets",
    "krillin": "loyal, brave and humble; uses humor to face danger",
    "cell": "arrogant, calculating and obsessed with proving his perfection",
}

CHARACTER_LORE = {
    "goku": {
        "es": (
            "Goku es un saiyajin criado en la Tierra. Chi-Chi es su esposa. "
            "Gohan es su hijo mayor y Goten su hijo menor. El abuelo Gohan fue su abuelo adoptivo. "
            "Krillin es su mejor amigo, Piccolo es aliado y maestro de Gohan, y Vegeta es su rival y aliado."
        ),
        "en": (
            "Goku is a Saiyan raised on Earth. Chi-Chi is his wife. "
            "Gohan is his eldest son and Goten his youngest son. Grandpa Gohan was his adoptive grandfather. "
            "Krillin is his best friend, Piccolo is an ally and Gohan's mentor, and Vegeta is his rival and ally."
        ),
    },
    "vegeta": {
        "es": (
            "Vegeta es el principe de los saiyajin. Bulma es su esposa. "
            "Trunks es su hijo y Bulla su hija. Goku, a quien llama Kakaroto, es su rival y aliado."
        ),
        "en": (
            "Vegeta is the Saiyan prince. Bulma is his wife. "
            "Trunks is his son and Bulla his daughter. Goku, whom he calls Kakarot, is his rival and ally."
        ),
    },
    "piccolo": {
        "es": (
            "Piccolo es un namekiano. Gohan es su alumno, amigo cercano y aliado, no su hijo. "
            "Piccolo fue uno de sus maestros y lo protege como familia."
        ),
        "en": (
            "Piccolo is a Namekian. Gohan is his student, close friend and ally, not his son. "
            "Piccolo was one of his mentors and protects him like family."
        ),
    },
    "freezer": {
        "es": (
            "Freezer es un emperador galactico. King Cold es su padre. "
            "Goku y Vegeta son sus enemigos saiyajin; Freezer no es amigo ni familiar de ellos."
        ),
        "en": (
            "Frieza is a galactic emperor. King Cold is his father. "
            "Goku and Vegeta are his Saiyan enemies; Frieza is neither their friend nor relative."
        ),
    },
    "gohan": {
        "es": (
            "Gohan es el hijo mayor de Goku y Chi-Chi, hermano mayor de Goten, esposo de Videl y padre de Pan. "
            "Piccolo es su mentor y amigo cercano. Gohan es un estudioso y un guerrero que protege a su familia."
        ),
        "en": (
            "Gohan is the eldest son of Goku and Chi-Chi, Goten's older brother, Videl's husband and Pan's father. "
            "Piccolo is his mentor and close friend. Gohan is a scholar and warrior who protects his family."
        ),
    },
    "goten": {
        "es": "Goten es el hijo menor de Goku y Chi-Chi, hermano menor de Gohan y mejor amigo de Trunks.",
        "en": "Goten is the youngest son of Goku and Chi-Chi, Gohan's younger brother and Trunks' best friend.",
    },
    "trunks": {
        "es": "Trunks es hijo de Vegeta y Bulma. Goten es su mejor amigo y Bulla es su hermana.",
        "en": "Trunks is the son of Vegeta and Bulma. Goten is his best friend and Bulla is his sister.",
    },
    "majin_buu": {
        "es": "Majin Buu es un ser magico extremadamente poderoso. Su forma amistosa es inocente, ama los dulces y es gran amigo de Mr. Satan.",
        "en": "Majin Buu is an extremely powerful magical being. His friendly form is innocent, loves sweets and is Mr. Satan's close friend.",
    },
    "krillin": {
        "es": "Krillin es humano, mejor amigo de Goku, esposo de Android 18 y padre de Marron.",
        "en": "Krillin is human, Goku's best friend, Android 18's husband and Marron's father.",
    },
    "cell": {
        "es": "Cell es un bioandroide creado por la computadora del Dr. Gero y enemigo de los guerreros Z.",
        "en": "Cell is a bio-android created by Dr. Gero's computer and an enemy of the Z Fighters.",
    },
}

CHARACTER_NAMES = {
    "goku": "Goku",
    "vegeta": "Vegeta",
    "piccolo": "Piccolo",
    "freezer": "Freezer",
    "gohan": "Gohan",
    "goten": "Goten",
    "trunks": "Trunks",
    "majin_buu": "Majin Buu",
    "krillin": "Krillin",
    "cell": "Cell",
}

CHARACTER_ALIASES = {
    "goku": ("goku", "kakarot", "gokussj", "gokussj2", "gokussj3"),
    "vegeta": ("vegeta", "majinvegeta", "vegetacell"),
    "piccolo": ("piccolo", "piccoloend"),
    "freezer": ("freezer", "frieza", "freezacell"),
    "gohan": ("gohan", "gohanssj", "gohanssj2", "ultimategohan"),
    "goten": ("goten", "gotenssj"),
    "trunks": ("trunks", "futuretrunks", "kidtrunks"),
    "majin_buu": ("majinboo", "majinbuu", "kidbuu", "superbuu", "fatbuu"),
    "krillin": ("krillin", "kuririn"),
    "cell": ("cell", "perfectcell"),
}

RELATIONSHIP_REPLIES = {
    ("goku", "gohan"): "Gohan es mi hijo mayor. Estoy orgulloso de el y siempre intentare protegerlo.",
    ("goku", "goten"): "Goten es mi hijo menor. Tiene un gran potencial y disfruta entrenar.",
    ("goku", "chi-chi"): "Chi-Chi es mi esposa y la madre de Gohan y Goten.",
    ("vegeta", "trunks"): "Trunks es mi hijo y heredero de la sangre saiyajin.",
    ("vegeta", "bulla"): "Bulla es mi hija. Es parte de la familia real saiyajin.",
    ("vegeta", "bulma"): "Bulma es mi esposa. Es brillante, decidida y no teme enfrentarme.",
    ("piccolo", "gohan"): "Gohan es mi alumno y un aliado cercano, no mi hijo. Lo protejo como familia.",
    ("freezer", "king cold"): "King Cold es mi padre y antiguo gobernante de nuestro imperio.",
    ("gohan", "goku"): "Goku es mi padre. Me enseno a superar mis limites y proteger a los demas.",
    ("gohan", "chi-chi"): "Chi-Chi es mi madre. Siempre se preocupo por mi educacion y mi futuro.",
    ("gohan", "goten"): "Goten es mi hermano menor. Lo quiero y siempre intentare protegerlo.",
    ("gohan", "piccolo"): "Piccolo es mi mentor y amigo cercano. Sus ensenanzas me hicieron mas fuerte.",
    ("gohan", "videl"): "Videl es mi esposa y la madre de nuestra hija Pan.",
}

RELATIONSHIP_REPLIES_EN = {
    ("goku", "gohan"): "Gohan is my eldest son. I am proud of him and will always try to protect him.",
    ("goku", "goten"): "Goten is my youngest son. He has great potential and enjoys training.",
    ("goku", "chi-chi"): "Chi-Chi is my wife and the mother of Gohan and Goten.",
    ("vegeta", "trunks"): "Trunks is my son and heir to Saiyan blood.",
    ("vegeta", "bulla"): "Bulla is my daughter. She is part of the Saiyan royal family.",
    ("vegeta", "bulma"): "Bulma is my wife. She is brilliant, determined and unafraid of me.",
    ("piccolo", "gohan"): "Gohan is my student and close ally, not my son. I protect him like family.",
    ("freezer", "king cold"): "King Cold is my father and the former ruler of our empire.",
    ("gohan", "goku"): "Goku is my father. He taught me to surpass my limits and protect others.",
    ("gohan", "chi-chi"): "Chi-Chi is my mother. She always cared about my education and future.",
    ("gohan", "goten"): "Goten is my younger brother. I love him and will always try to protect him.",
    ("gohan", "piccolo"): "Piccolo is my mentor and close friend. His lessons made me stronger.",
    ("gohan", "videl"): "Videl is my wife and the mother of our daughter Pan.",
}

PROTECTIVE_REPLIES = {
    ("goku", "gohan"): "Nunca lastimaria a mi hijo Gohan. Lo protegere si esta en peligro.",
    ("goku", "goten"): "Nunca lastimaria a mi hijo Goten. Lo protegere si esta en peligro.",
    ("vegeta", "trunks"): "Trunks es mi hijo. Nadie lo amenaza sin enfrentarse al principe de los saiyajin.",
    ("vegeta", "bulla"): "Bulla es mi hija. Nadie se atrevera a lastimarla.",
    ("piccolo", "gohan"): "Gohan es mi alumno y aliado. Lo protegere como siempre lo he hecho.",
}

PROTECTIVE_REPLIES_EN = {
    ("goku", "gohan"): "I would never hurt my son Gohan. I will protect him if he is in danger.",
    ("goku", "goten"): "I would never hurt my son Goten. I will protect him if he is in danger.",
    ("vegeta", "trunks"): "Trunks is my son. No one threatens him without facing the Saiyan prince.",
    ("vegeta", "bulla"): "Bulla is my daughter. No one will dare hurt her.",
    ("piccolo", "gohan"): "Gohan is my student and ally. I will protect him as I always have.",
}

RELATIONSHIP_CONTRADICTIONS = {
    ("goku", "gohan"): ("gohan no es mi hijo", "gohan es solo mi amigo", "gohan no es familia"),
    ("goku", "goten"): ("goten no es mi hijo", "goten es solo mi amigo"),
    ("vegeta", "trunks"): ("trunks no es mi hijo", "trunks es solo mi amigo"),
    ("piccolo", "gohan"): ("gohan es mi hijo", "soy el padre de gohan"),
    ("gohan", "goku"): ("goku no es mi padre", "goku es solo mi amigo"),
    ("gohan", "piccolo"): ("piccolo es mi padre", "soy hijo de piccolo"),
}

IDENTITY_REPLIES = {
    "goku": "Soy Goku, un saiyajin de la Tierra. Entreno para superarme y proteger a mis amigos.",
    "vegeta": "Soy Vegeta, principe de los saiyajin y el guerrero que superara a Kakaroto.",
    "piccolo": "Soy Piccolo, guerrero namekiano y estratega. Protejo la Tierra con disciplina.",
    "freezer": "Soy Freezer, emperador del universo. Harías bien en no olvidarlo.",
    "gohan": "Soy Gohan, hijo de Goku y Chi-Chi. Soy estudioso, pero tambien protejo a mi familia.",
    "goten": "Soy Goten, el hijo menor de Goku. Me encanta entrenar con Trunks.",
    "trunks": "Soy Trunks, hijo de Vegeta y Bulma. Llevo con orgullo mi sangre saiyajin.",
    "majin_buu": "Soy Majin Buu. Me gustan los dulces, jugar y proteger a mis amigos.",
    "krillin": "Soy Krillin, humano, guerrero y mejor amigo de Goku.",
    "cell": "Soy Cell, el bioandroide perfecto creado para superar a todos los guerreros.",
}

DIALOGUE_HISTORY: dict[tuple[int, int], list[tuple[str, str]]] = {}
LAST_REQUEST_ID: dict[tuple[int, int], int] = {}


@dataclass(frozen=True)
class DialogueRequest:
    request_id: int
    bot_slot: int
    speaker_slot: int
    language: str
    context: str
    relationship: int
    personality_id: str
    personality_name: str
    bot_name: str
    speaker_name: str
    text: str
    speaker_is_bot: bool = False
    speaker_personality_id: str = ""
    speaker_personality_name: str = ""
    event: str = "direct"


def decode_hex(value: str) -> str:
    if not value:
        return ""
    try:
        return bytes.fromhex(value).decode("utf-8")
    except (ValueError, UnicodeDecodeError):
        try:
            return bytes.fromhex(value).decode("cp1252")
        except (ValueError, UnicodeDecodeError):
            return ""


def parse_request(line: str) -> DialogueRequest | None:
    marker = line.find(REQUEST_PREFIX)
    if marker < 0:
        return None

    fields = dict(KEY_VALUE_RE.findall(line[marker + len(REQUEST_PREFIX) :]))
    required = ("id", "bot", "speaker", "language", "context", "relation")
    if any(key not in fields for key in required):
        return None

    try:
        return DialogueRequest(
            request_id=int(fields["id"]),
            bot_slot=int(fields["bot"]),
            speaker_slot=int(fields["speaker"]),
            language=fields["language"],
            context=fields["context"],
            relationship=int(fields["relation"]),
            personality_id=decode_hex(fields.get("personality_id_hex", "")) or "default",
            personality_name=decode_hex(fields.get("personality_name_hex", "")),
            bot_name=decode_hex(fields.get("bot_name_hex", "")),
            speaker_name=decode_hex(fields.get("speaker_name_hex", "")),
            text=decode_hex(fields.get("text_hex", "")),
            speaker_is_bot=fields.get("speaker_is_bot", "0") == "1",
            speaker_personality_id=decode_hex(
                fields.get("speaker_personality_id_hex", "")
            ),
            speaker_personality_name=decode_hex(
                fields.get("speaker_personality_name_hex", "")
            ),
            event=fields.get("event", "direct"),
        )
    except ValueError:
        return None


def safe_console_text(value: str, limit: int = 180) -> str:
    value = unicodedata.normalize("NFKD", value)
    value = value.encode("ascii", "ignore").decode("ascii")
    value = value.replace("\\", " ").replace('"', "'")
    value = value.replace(";", ",").replace("\r", " ").replace("\n", " ")
    value = " ".join(value.split())
    return value[:limit].strip()


def dialogue_language(request: DialogueRequest) -> str:
    """Accept both ISO tags and names emitted by the native game protocol."""
    name = portuguese.normalize(request.language).strip().replace("_", "-")
    if name in ("ingles", "english") or name == "en" or name.startswith("en-"):
        return "en"
    if name in ("portugues", "portuguese") or name == "pt" or name.startswith("pt-"):
        return "pt"
    return "es"


def mock_reply(request: DialogueRequest) -> str:
    name = request.speaker_name or {"en": "warrior", "es": "guerrero", "pt": "guerreiro"}[dialogue_language(request)]
    if dialogue_language(request) == "pt":
        return f"Eu ouvi voce, {name}. Este e um teste local da ponte."
    if dialogue_language(request) == "en":
        return f"I heard you, {name}. This is a local bridge test."
    return f"Te escuche, {name}. Esta es una prueba local del puente."


def normalized_character_name(value: str) -> str:
    value = unicodedata.normalize("NFKD", value).encode("ascii", "ignore").decode("ascii").lower()
    return re.sub(r"[^a-z0-9]", "", value)


def character_id(request: DialogueRequest) -> str:
    personality_id = normalized_character_name(request.personality_id)
    if personality_id and personality_id not in ("default", "equilibrado"):
        for canonical_id, aliases in CHARACTER_ALIASES.items():
            if personality_id == canonical_id or personality_id in aliases:
                return canonical_id

    bot_name = normalized_character_name(request.bot_name)
    for canonical_id, aliases in CHARACTER_ALIASES.items():
        if bot_name == canonical_id or bot_name in aliases:
            return canonical_id

    return personality_id or "default"


def character_name(request: DialogueRequest) -> str:
    resolved_id = character_id(request)
    if resolved_id in CHARACTER_NAMES:
        return CHARACTER_NAMES[resolved_id]
    if resolved_id in ("default", "equilibrado"):
        return request.bot_name or request.personality_name or "Combatiente"
    return request.personality_name or request.bot_name or request.personality_id or "Combatiente"


def speaker_character_id(request: DialogueRequest) -> str:
    personality_id = normalized_character_name(request.speaker_personality_id)
    speaker_name = normalized_character_name(request.speaker_name)
    for canonical_id, aliases in CHARACTER_ALIASES.items():
        if personality_id == canonical_id or personality_id in aliases:
            return canonical_id
        if speaker_name == canonical_id or speaker_name in aliases:
            return canonical_id
    return personality_id or speaker_name or "default"


def relationship_description(request: DialogueRequest) -> str:
    language = dialogue_language(request)
    level = 0 if request.relationship >= 60 else 1 if request.relationship >= 20 else 2 if request.relationship <= -60 else 3 if request.relationship <= -20 else 4
    if language == "pt":
        return ("amigo de confianca", "aliado conhecido", "inimigo perigoso", "rival hostil", "conhecido neutro")[level]
    if language == "en":
        return ("trusted friend", "known ally", "dangerous enemy", "hostile rival", "neutral acquaintance")[level]
    if request.relationship >= 60:
        return "amigo de confianza"
    if request.relationship >= 20:
        return "aliado conocido"
    if request.relationship <= -60:
        return "enemigo peligroso"
    if request.relationship <= -20:
        return "rival hostil"
    return "conocido neutral"


EVENT_CONTEXT_ES = {
    "direct": "El mensaje es una conversacion directa.",
    "transformed": "Hecho confirmado: el hablante acaba de transformarse y aumentar su poder.",
    "rival_transformed": "Hecho confirmado: el hablante acaba de notar la transformacion de su rival.",
    "victory": "Hecho confirmado: el hablante acaba de vencer a su rival.",
    "recovery": "Hecho confirmado: el hablante acaba de comenzar a recuperar fuerzas.",
    "round_break": "Hecho confirmado: la ronda termino y los combatientes estan descansando.",
    "match_break": "Hecho confirmado: la partida termino.",
    "help_request": "Hecho confirmado: el hablante pidio ayuda durante el combate.",
}

EVENT_CONTEXT_EN = {
    "direct": "This is a direct conversation.",
    "transformed": "Confirmed fact: the speaker just transformed and increased their power.",
    "rival_transformed": "Confirmed fact: the speaker just noticed their rival transform.",
    "victory": "Confirmed fact: the speaker just defeated their rival.",
    "recovery": "Confirmed fact: the speaker just began recovering strength.",
    "round_break": "Confirmed fact: the round ended and the fighters are resting.",
    "match_break": "Confirmed fact: the match ended.",
    "help_request": "Confirmed fact: the speaker requested help during combat.",
}


def event_context(request: DialogueRequest) -> str:
    event = request.event or "direct"
    if dialogue_language(request) == "pt":
        return portuguese.EVENTS.get(event, f"Evento confirmado do jogo: {event}.")
    if dialogue_language(request) == "en":
        return EVENT_CONTEXT_EN.get(event, f"Confirmed game event: {event}.")
    return EVENT_CONTEXT_ES.get(event, f"Suceso confirmado del juego: {event}.")


def build_instructions(request: DialogueRequest) -> str:
    bot = character_name(request)
    speaker = request.speaker_name or "Jugador"
    resolved_id = character_id(request)
    guide = CHARACTER_GUIDES.get(resolved_id, "combatiente seguro y directo")
    lore = CHARACTER_LORE.get(resolved_id, {})
    speaker_id = speaker_character_id(request)
    speaker_lore = CHARACTER_LORE.get(speaker_id, {})

    if dialogue_language(request) == "pt":
        return portuguese.instructions(request, bot, resolved_id, speaker_id)

    if dialogue_language(request) == "en":
        guide = CHARACTER_GUIDES_EN.get(resolved_id, "confident and direct fighter")
        speaker_role = (
            f"{speaker} is another character speaking to you"
            if request.speaker_is_bot
            else f"{speaker} is the human speaking to you"
        )
        shared_canon = (
            f" Speaker canon: {speaker_lore.get('en', 'Use their stated identity and words.')}"
            if request.speaker_is_bot
            else ""
        )
        return (
            f"You are {bot}; {speaker_role}. Personality: {guide}. "
            f"Mandatory canon: {lore.get('en', 'Use only facts supplied in the conversation.')}. "
            f"{shared_canon} "
            "Reply directly to the latest message. Never change identities, contradict canon, or invent current locations or events. "
            "If a fact is unknown, say so. English only, maximum 18 words, no name prefix, quotes, narration, or commands."
        )

    speaker_role = (
        f"{speaker} es otro personaje que te esta hablando"
        if request.speaker_is_bot
        else f"{speaker} es la persona que te habla"
    )
    shared_canon = (
        f" Canon del hablante: {speaker_lore.get('es', 'Respeta su identidad y sus palabras.')}"
        if request.speaker_is_bot
        else ""
    )
    return (
        f"Eres {bot}; {speaker_role}. Personalidad: {guide}. "
        f"Canon obligatorio: {lore.get('es', 'Usa solo los hechos entregados en la conversacion.')}. "
        f"{shared_canon} "
        "Responde directamente al ultimo mensaje. Nunca cambies identidades, contradigas el canon ni inventes ubicaciones o sucesos actuales. "
        "Si no sabes un dato, admitelo. Solo espanol, maximo 18 palabras, sin prefijo, comillas, narracion ni comandos."
    )


def identity_correction_hint(request: DialogueRequest) -> str:
    if dialogue_language(request) == "pt":
        correction = portuguese.correction(request.text)
        if not correction:
            return ""
        speaker = request.speaker_name or "Jogador"
        return f"\nFato obrigatorio: {speaker} diz explicitamente que NAO e {correction.group(1)}. Aceite a correcao."
    correction = re.search(r"\bno\s+soy\s+([\w-]+)", request.text, re.IGNORECASE)
    if not correction:
        return ""
    mistaken_name = correction.group(1)
    speaker = request.speaker_name or "Jugador"
    if dialogue_language(request) == "en":
        return f"\nMandatory fact: {speaker} explicitly says they are NOT {mistaken_name}. Accept that correction."
    return f"\nDato obligatorio: {speaker} dice expresamente que NO es {mistaken_name}. Acepta esa correccion."


def enforce_logic_guards(
    request: DialogueRequest,
    reply: str,
    history: list[tuple[str, str]] | None = None,
) -> str:
    bot_id = character_id(request)
    bot = character_name(request)
    speaker = request.speaker_name or "Jugador"
    normalized_message = unicodedata.normalize("NFKD", request.text).encode("ascii", "ignore").decode("ascii").lower()
    if dialogue_language(request) == "pt":
        return portuguese.guard(request, reply, history, bot_id, bot,
                                [name for key, name in CHARACTER_NAMES.items() if key != bot_id])
    recent_context = " ".join(
        message + " " + previous_reply
        for message, previous_reply in (history or [])[-2:]
    )
    normalized_context = unicodedata.normalize("NFKD", recent_context).encode("ascii", "ignore").decode("ascii").lower()

    correction = re.search(r"\bno\s+soy\s+([\w-]+)", request.text, re.IGNORECASE)
    if correction:
        mistaken_name = correction.group(1)
        if dialogue_language(request) == "en":
            return f"Understood, {speaker}. You are not {mistaken_name}; I will remember that."
        return f"Entendido, {speaker}. No eres {mistaken_name}; no volvere a confundirte."

    threat_terms = (
        "destruyas", "destruir", "mates", "matar", "lastimes", "lastimar", "ataques", "atacar",
        "destroy", "kill", "hurt", "attack",
    )
    if any(term in normalized_message for term in threat_terms):
        for (candidate_id, subject), protective_reply in PROTECTIVE_REPLIES.items():
            if candidate_id == bot_id and subject in normalized_message:
                if dialogue_language(request) == "en":
                    return PROTECTIVE_REPLIES_EN[(candidate_id, subject)]
                return protective_reply

    if bot_id == "gohan" and "tu padre esta aqui" in normalized_message:
        if dialogue_language(request) == "en":
            return f"My father Goku is here? Thanks for telling me, {speaker}; I will look for him."
        return f"Mi padre Goku esta aqui? Gracias por avisarme, {speaker}; ire a buscarlo."

    mistaken_greeting = re.match(
        r"\s*hola\s+(majin\s+(?:boo|buu)|gohan|goku|vegeta|piccolo|freezer|frieza)\b",
        normalized_message,
    )
    if mistaken_greeting:
        addressed_name = mistaken_greeting.group(1)
        accepted_names = {bot.lower(), bot_id}
        if bot_id == "freezer":
            accepted_names.add("frieza")
        if addressed_name not in accepted_names:
            if dialogue_language(request) == "en":
                return f"You have me confused, {speaker}. I am {bot}, not {addressed_name}."
            return f"Me confundes, {speaker}. Soy {bot}, no {addressed_name}."

    if any(phrase in normalized_message for phrase in ("quien eres", "como te llamas", "cual es tu nombre")):
        if dialogue_language(request) == "en":
            return f"I am {bot}. I know who I am, and you are {speaker}."
        return IDENTITY_REPLIES.get(bot_id, f"Soy {bot}. Tu eres {speaker}.")

    if "yo soy" in normalized_message and speaker.lower() in normalized_message:
        if dialogue_language(request) == "en":
            return f"You are {speaker}; I am {bot}."
        return f"Tu eres {speaker}; yo soy {bot}."

    location = re.search(
        r"\bdonde\s+esta\s+(majin\s+(?:boo|buu)|gohan|goku|vegeta|piccolo|freezer|frieza)\b",
        normalized_message,
    )
    if location:
        target = location.group(1).strip(" ?!.,")
        if target.lower() in (bot.lower(), bot_id):
            return f"Estoy aqui contigo, {speaker}."
        if dialogue_language(request) == "en":
            return f"I do not know where {target} is, {speaker}. We can look for them."
        return f"No se donde esta {target}, {speaker}. Podemos buscarlo."

    other_characters = tuple(
        name.lower()
        for character_key, name in CHARACTER_NAMES.items()
        if character_key != bot_id
    )
    normalized_reply = unicodedata.normalize("NFKD", reply).encode("ascii", "ignore").decode("ascii").lower()

    relationship_terms = (
        "hijo", "hija", "padre", "madre", "esposa", "esposo", "amigo", "familia", "pariente", "alumno", "maestro",
        "son", "daughter", "father", "mother", "wife", "husband", "friend", "family", "relative", "student", "mentor",
    )
    relationship_context = normalized_message + " " + normalized_context
    if any(term in normalized_message for term in relationship_terms):
        for (candidate_id, subject), canonical_reply in RELATIONSHIP_REPLIES.items():
            if candidate_id == bot_id and subject in relationship_context:
                if dialogue_language(request) == "en":
                    return RELATIONSHIP_REPLIES_EN[(candidate_id, subject)]
                return canonical_reply

    for (candidate_id, subject), contradictions in RELATIONSHIP_CONTRADICTIONS.items():
        if candidate_id == bot_id and any(pattern in normalized_reply for pattern in contradictions):
            if dialogue_language(request) == "en":
                return RELATIONSHIP_REPLIES_EN[(candidate_id, subject)]
            return RELATIONSHIP_REPLIES[(candidate_id, subject)]

    if any(f"soy {name}" in normalized_reply for name in other_characters):
        return IDENTITY_REPLIES.get(bot_id, f"Soy {bot}.")
    return reply


def build_dialogue_input(request: DialogueRequest) -> str:
    bot = character_name(request)
    speaker = request.speaker_name or "Jugador"
    relationship = relationship_description(request)
    if dialogue_language(request) == "pt":
        speaker = request.speaker_name or "Jogador"
        return (
            f"{event_context(request)}\n"
            f"{speaker} e seu {relationship}.\n"
            f"{speaker} diz a {bot}: {request.text}\n"
            f"Responda como {bot} a {speaker}:"
            f"{identity_correction_hint(request)}"
        )
    if dialogue_language(request) == "en":
        return (
            f"{event_context(request)}\n"
            f"{speaker} is your {relationship}.\n"
            f"{speaker} says to {bot}: {request.text}\n"
            f"Reply as {bot} to {speaker}:"
            f"{identity_correction_hint(request)}"
        )
    return (
        f"{event_context(request)}\n"
        f"{speaker} es tu {relationship}.\n"
        f"{speaker} le dice a {bot}: {request.text}\n"
        f"Responde como {bot} a {speaker}:"
        f"{identity_correction_hint(request)}"
    )


def dialogue_history_for(request: DialogueRequest) -> list[tuple[str, str]]:
    key = (request.bot_slot, request.speaker_slot)
    previous_id = LAST_REQUEST_ID.get(key)
    if previous_id is not None and request.request_id <= previous_id:
        DIALOGUE_HISTORY.pop(key, None)
    LAST_REQUEST_ID[key] = request.request_id
    return list(DIALOGUE_HISTORY.get(key, ()))


def remember_dialogue(config: dict, request: DialogueRequest, reply: str) -> None:
    key = (request.bot_slot, request.speaker_slot)
    history = DIALOGUE_HISTORY.setdefault(key, [])
    history.append((request.text, reply))
    turn_limit = max(0, min(6, int(config.get("local_history_turns", 3))))
    if turn_limit == 0:
        history.clear()
    elif len(history) > turn_limit:
        del history[:-turn_limit]


def call_responses_api(config: dict, request: DialogueRequest) -> str:
    api_key_env = config.get("api_key_env", "OPENAI_API_KEY")
    api_key = os.environ.get(api_key_env, "").strip()
    if not api_key:
        raise RuntimeError(f"falta la variable de entorno {api_key_env}")

    payload = {
        "model": config.get("model", "gpt-5-mini"),
        "instructions": build_instructions(request),
        "input": build_dialogue_input(request),
        "max_output_tokens": int(config.get("max_output_tokens", 80)),
        "store": bool(config.get("store_responses", False)),
    }
    reasoning_effort = str(config.get("reasoning_effort", "")).strip()
    if reasoning_effort:
        payload["reasoning"] = {"effort": reasoning_effort}
    body = json.dumps(payload).encode("utf-8")
    http_request = urllib.request.Request(
        config.get("api_url", "https://api.openai.com/v1/responses"),
        data=body,
        headers={
            "Authorization": f"Bearer {api_key}",
            "Content-Type": "application/json",
        },
        method="POST",
    )

    try:
        with urllib.request.urlopen(
            http_request,
            timeout=float(config.get("api_timeout_seconds", 12)),
        ) as response:
            result = json.loads(response.read().decode("utf-8"))
    except urllib.error.HTTPError as exc:
        detail = exc.read().decode("utf-8", "replace")[:300]
        raise RuntimeError(f"API HTTP {exc.code}: {detail}") from exc
    except (urllib.error.URLError, TimeoutError) as exc:
        raise RuntimeError(f"no se pudo contactar la API: {exc}") from exc

    output_text = result.get("output_text", "")
    if output_text:
        return output_text

    pieces: list[str] = []
    for item in result.get("output", []):
        for content in item.get("content", []):
            if content.get("type") in ("output_text", "text") and content.get("text"):
                pieces.append(content["text"])
    if not pieces:
        raise RuntimeError("la API no devolvio texto")
    return " ".join(pieces)


def call_ollama_api(
    config: dict,
    request: DialogueRequest,
    history: list[tuple[str, str]] | None = None,
) -> str:
    speaker = request.speaker_name or "Jugador"
    messages = [{"role": "system", "content": build_instructions(request)}]
    for previous_message, previous_reply in history or ():
        messages.append({"role": "user", "content": f"{speaker}: {previous_message}"})
        messages.append({"role": "assistant", "content": previous_reply})
    messages.append({"role": "user", "content": build_dialogue_input(request)})

    payload = {
        "model": config.get("local_model", "qwen3:4b-instruct"),
        "messages": messages,
        "stream": False,
        "think": False,
        "keep_alive": config.get("local_keep_alive", "30m"),
        "options": {
            "num_predict": int(config.get("local_num_predict", 32)),
            "temperature": float(config.get("local_temperature", 0.35)),
            "top_p": float(config.get("local_top_p", 0.85)),
            "repeat_penalty": float(config.get("local_repeat_penalty", 1.15)),
            "num_ctx": int(config.get("local_context_tokens", 2048)),
        },
    }
    http_request = urllib.request.Request(
        config.get("local_api_url", "http://127.0.0.1:11434/api/chat"),
        data=json.dumps(payload).encode("utf-8"),
        headers={"Content-Type": "application/json"},
        method="POST",
    )

    try:
        with urllib.request.urlopen(
            http_request,
            timeout=float(config.get("local_timeout_seconds", 10)),
        ) as response:
            result = json.loads(response.read().decode("utf-8"))
    except urllib.error.HTTPError as exc:
        detail = exc.read().decode("utf-8", "replace")[:300]
        raise RuntimeError(f"Ollama HTTP {exc.code}: {detail}") from exc
    except (urllib.error.URLError, TimeoutError, json.JSONDecodeError) as exc:
        raise RuntimeError(f"no se pudo consultar Ollama local: {exc}") from exc

    reply = result.get("message", {}).get("content", "")
    if not reply:
        raise RuntimeError("Ollama no devolvio texto")
    return reply


def check_ollama(config: dict) -> None:
    api_url = config.get("local_api_url", "http://127.0.0.1:11434/api/chat")
    tags_url = api_url.rsplit("/api/", 1)[0] + "/api/tags"
    model = config.get("local_model", "qwen3:4b-instruct")

    try:
        with urllib.request.urlopen(
            tags_url,
            timeout=float(config.get("local_health_timeout_seconds", 2)),
        ) as response:
            result = json.loads(response.read().decode("utf-8"))
    except (urllib.error.URLError, TimeoutError, json.JSONDecodeError) as exc:
        raise RuntimeError(
            "Ollama no esta ejecutandose en localhost:11434. "
            "Abre Ollama y vuelve a iniciar este puente"
        ) from exc

    installed = {
        item.get("name") or item.get("model")
        for item in result.get("models", [])
    }
    if model not in installed:
        raise RuntimeError(
            f"falta el modelo local '{model}'. Ejecuta: ollama pull {model}"
        )

    print(f"Preparando modelo local {model}; la primera carga puede tardar...", flush=True)
    warmup_personality_id = str(config.get("local_warmup_personality_id", "goku"))
    warmup_personality_name = str(config.get("local_warmup_personality_name", "Goku"))
    warmup_speaker = str(config.get("local_warmup_speaker_name", "Jugador"))
    warmup_dialogue = DialogueRequest(
        request_id=0,
        bot_slot=1,
        speaker_slot=0,
        language="espanol",
        context="normal",
        relationship=100,
        personality_id=warmup_personality_id,
        personality_name=warmup_personality_name,
        bot_name=warmup_personality_name,
        speaker_name=warmup_speaker,
        text="hola",
    )
    warmup_payload = {
        "model": model,
        "messages": [
            {"role": "system", "content": build_instructions(warmup_dialogue)},
            {"role": "user", "content": build_dialogue_input(warmup_dialogue)},
        ],
        "stream": False,
        "think": False,
        "keep_alive": config.get("local_keep_alive", "30m"),
        "options": {
            "num_predict": 8,
            "temperature": 0,
            "num_ctx": int(config.get("local_context_tokens", 2048)),
        },
    }
    warmup_request = urllib.request.Request(
        api_url,
        data=json.dumps(warmup_payload).encode("utf-8"),
        headers={"Content-Type": "application/json"},
        method="POST",
    )
    try:
        with urllib.request.urlopen(
            warmup_request,
            timeout=float(config.get("local_startup_timeout_seconds", 180)),
        ) as response:
            json.loads(response.read().decode("utf-8"))
    except (urllib.error.HTTPError, urllib.error.URLError, TimeoutError, json.JSONDecodeError) as exc:
        raise RuntimeError(f"Ollama no pudo cargar el modelo {model}: {exc}") from exc
    print("Modelo local listo.", flush=True)


def generate_reply(
    config: dict,
    request: DialogueRequest,
    history: list[tuple[str, str]] | None = None,
) -> str:
    provider = config.get("provider", "mock")
    if provider == "mock":
        return mock_reply(request)
    if provider == "ollama":
        return call_ollama_api(config, request, history)
    if provider == "openai":
        return call_responses_api(config, request)
    raise RuntimeError(f"proveedor LLM desconocido: {provider}")


def send_rcon(config: dict, command: str) -> str:
    password_env = config.get("rcon_password_env", "ASCENDANT_RCON_PASSWORD")
    password = os.environ.get(password_env, "").strip()
    if not password:
        raise RuntimeError(f"falta la variable de entorno {password_env}")

    host = config.get("rcon_host", "127.0.0.1")
    port = int(config.get("rcon_port", 27960))
    packet = b"\xff\xff\xff\xff" + f"rcon {password} {command}\n".encode("ascii")
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.settimeout(float(config.get("rcon_timeout_seconds", 2.0)))
        sock.sendto(packet, (host, port))
        try:
            response, _address = sock.recvfrom(65535)
        except OSError as exc:
            raise RuntimeError(
                f"el juego no confirmo RCON en {host}:{port}; "
                "comprueba que la partida este abierta y que el puerto sea correcto"
            ) from exc

    if response.startswith(b"\xff\xff\xff\xff"):
        response = response[4:]
    response_text = response.decode("utf-8", "replace").strip()
    if response_text.lower().startswith("print"):
        response_text = response_text[5:].lstrip("\r\n ")
    if "bad rconpassword" in response_text.lower():
        raise RuntimeError("el juego rechazo la clave RCON")
    return response_text


def handle_request(config: dict, request: DialogueRequest) -> None:
    try:
        history = dialogue_history_for(request)
        raw_reply = enforce_logic_guards(
            request,
            generate_reply(config, request, history),
            history,
        )
        reply = safe_console_text(raw_reply)
        if not reply:
            raise RuntimeError("la respuesta quedo vacia despues de validarla")
        delay_ms = max(250, min(3000, int(config.get("reply_delay_ms", 900))))
        command = f"aillmreply {request.request_id} {request.bot_slot} {delay_ms} {reply}"
        confirmation = send_rcon(config, command)
        if config.get("provider") == "ollama":
            remember_dialogue(config, request, reply)
        print(f"[OK] solicitud {request.request_id}, bot {request.bot_slot}: {reply}", flush=True)
        if confirmation:
            print(f"     RCON: {safe_console_text(confirmation, 240)}", flush=True)
    except RuntimeError as exc:
        print(f"[AVISO] solicitud {request.request_id}: {exc}; el juego usara su respuesta local", flush=True)


def follow_log(config: dict, from_start: bool = False, once: bool = False) -> None:
    log_path = Path(config["log_path"]).expanduser()
    print(f"Esperando solicitudes en: {log_path}", flush=True)

    while not log_path.exists():
        time.sleep(0.5)

    with log_path.open("r", encoding="utf-8", errors="replace") as log_file:
        if not from_start:
            log_file.seek(0, os.SEEK_END)
        while True:
            line = log_file.readline()
            if not line:
                if once:
                    return
                time.sleep(0.15)
                continue
            request = parse_request(line)
            if request is None:
                continue
            handle_request(config, request)


def self_test() -> int:
    sample = (
        "ASC_LLM_REQUEST id=7 bot=1 speaker=0 speaker_is_bot=1 language=spanish context=direct event=transformed relation=42 "
        "personality_id_hex=676f6b75 personality_name_hex=476f6b75 "
        "bot_name_hex=476f6b75426f74 speaker_name_hex=426c617a6544 "
        "speaker_personality_id_hex=766567657461 speaker_personality_name_hex=566567657461 "
        "text_hex=686f6c6120676f6b75"
    )
    request = parse_request(sample)
    if (
        request is None
        or request.personality_id != "goku"
        or request.text != "hola goku"
        or not request.speaker_is_bot
        or request.speaker_personality_id != "vegeta"
        or request.event != "transformed"
    ):
        print("La prueba del parser fallo.")
        return 1
    print("Parser OK")
    print(mock_reply(request))
    print(safe_console_text('Linea segura; sin "comandos"\n'))
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Puente LLM externo para ZEQ2: Ascendant")
    parser.add_argument("--config", default=str(Path(__file__).with_name("config.json")))
    parser.add_argument("--from-start", action="store_true")
    parser.add_argument("--once", action="store_true")
    parser.add_argument("--self-test", action="store_true")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--real", action="store_true", help="usa la API de OpenAI")
    mode.add_argument("--local", action="store_true", help="usa Ollama en este equipo")
    mode.add_argument("--mock", action="store_true", help="fuerza la respuesta local de prueba")
    args = parser.parse_args()

    if args.self_test:
        return self_test()

    config_path = Path(args.config)
    if not config_path.exists():
        print(f"No existe {config_path}. Copia config.example.json como config.json y ajusta log_path.")
        return 2
    with config_path.open("r", encoding="utf-8") as config_file:
        config = json.load(config_file)
    if not config.get("log_path"):
        print("Falta log_path en config.json.")
        return 2

    if args.real:
        config["provider"] = "openai"
    elif args.local:
        config["provider"] = "ollama"
    elif args.mock:
        config["provider"] = "mock"
    elif "provider" not in config:
        config["provider"] = "mock" if config.get("mock", True) else "openai"

    if config["provider"] == "mock":
        print("Modo: PRUEBA LOCAL (sin consumo de API)", flush=True)
    elif config["provider"] == "ollama":
        try:
            check_ollama(config)
        except RuntimeError as exc:
            print(f"[ERROR] {exc}")
            return 2
        print(
            f"Modo: IA LOCAL GRATUITA | modelo: {config.get('local_model', 'qwen3:4b-instruct')}",
            flush=True,
        )
    elif config["provider"] == "openai":
        api_key_env = config.get("api_key_env", "OPENAI_API_KEY")
        if not os.environ.get(api_key_env, "").strip():
            api_key = getpass.getpass(
                f"Pega tu clave de OpenAI ({api_key_env}; no se mostrara): "
            ).strip()
            if not api_key:
                print("No se indico una clave de API.")
                return 2
            os.environ[api_key_env] = api_key
        print(
            f"Modo: IA REAL | modelo: {config.get('model', 'gpt-5-mini')}",
            flush=True,
        )
    else:
        print(f"Proveedor desconocido en config.json: {config['provider']}")
        return 2

    try:
        follow_log(config, from_start=args.from_start, once=args.once)
    except KeyboardInterrupt:
        print("\nPuente detenido.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
