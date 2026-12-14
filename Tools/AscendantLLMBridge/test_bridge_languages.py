"""Offline language regression tests. Never reads config or contacts a provider/server."""
import unittest
from dataclasses import replace
from unittest.mock import patch

import ascendant_llm_bridge as bridge
import ascendant_portuguese as pt


class LanguageTests(unittest.TestCase):
    def setUp(self):
        self.network = patch("urllib.request.urlopen", side_effect=AssertionError("network forbidden"))
        self.network.start()
        self.addCleanup(self.network.stop)
        self.request = bridge.DialogueRequest(1, 1, 0, "portugues", "direct", 60,
                                             "goku", "Goku", "Goku", "BlazeD_ggs", "ola")

    def request_for(self, **kwargs):
        return replace(self.request, **kwargs)

    def test_protocol_and_locale_aliases(self):
        for language in ("en", "en-US", "en_GB", "English", "ingles", "inglés", " INGLÊS "):
            with self.subTest(language=language):
                self.assertEqual(bridge.dialogue_language(self.request_for(language=language)), "en")
        for language in ("pt", "pt-BR", "pt_PT", "portugues", "Português", "portuguese"):
            with self.subTest(language=language):
                self.assertEqual(bridge.dialogue_language(self.request_for(language=language)), "pt")
        for language in ("es", "espanol", "spanish", "Español", "unknown", ""):
            self.assertEqual(bridge.dialogue_language(self.request_for(language=language)), "es")

    def test_mock_and_instructions(self):
        for language, marker in (("ingles", "English only"), ("espanol", "Solo espanol"), ("portugues", "Somente portugues")):
            request = self.request_for(language=language)
            self.assertIn(marker, bridge.build_instructions(request))
            self.assertIn("BlazeD_ggs", bridge.mock_reply(request))
        self.assertIn("I heard you", bridge.mock_reply(self.request_for(language="ingles")))
        self.assertIn("Eu ouvi voce", bridge.mock_reply(self.request))

    def test_all_character_guides_and_canon(self):
        self.assertEqual(set(bridge.CHARACTER_GUIDES_EN), set(pt.GUIDES))
        self.assertEqual(set(bridge.CHARACTER_LORE), set(pt.LORE))
        for key, name in bridge.CHARACTER_NAMES.items():
            request = self.request_for(personality_id=key, bot_name=name)
            self.assertIn(pt.GUIDES[key], bridge.build_instructions(request))
            self.assertIn(pt.LORE[key], bridge.build_instructions(request))

    def test_events_and_relationships(self):
        self.assertEqual(set(bridge.EVENT_CONTEXT_EN), set(pt.EVENTS))
        for event, text in pt.EVENTS.items():
            self.assertEqual(bridge.event_context(self.request_for(event=event)), text)
        for value, word in ((60, "amigo"), (20, "aliado"), (-60, "inimigo"), (-20, "rival"), (0, "neutro")):
            self.assertIn(word, bridge.relationship_description(self.request_for(relationship=value)))
        self.assertIn("trusted friend", bridge.relationship_description(self.request_for(language="ingles")))
        self.assertIn("amigo de confianza", bridge.relationship_description(self.request_for(language="espanol")))

    def test_canon_guard_coverage(self):
        self.assertEqual(set(bridge.RELATIONSHIP_REPLIES_EN), set(pt.RELATIONSHIPS))
        self.assertEqual(set(bridge.PROTECTIVE_REPLIES_EN), set(pt.PROTECTIVE))
        for (character, subject), answer in pt.RELATIONSHIPS.items():
            request = self.request_for(personality_id=character, bot_name=bridge.CHARACTER_NAMES[character],
                                       text=f"Ele e seu parente? {subject}")
            self.assertEqual(bridge.enforce_logic_guards(request, "resposta"), answer)
        for (character, subject), answer in pt.PROTECTIVE.items():
            request = self.request_for(personality_id=character, bot_name=bridge.CHARACTER_NAMES[character],
                                       text=f"Vai atacar {subject}?")
            self.assertEqual(bridge.enforce_logic_guards(request, "resposta"), answer)

    def test_correction_locations_and_identity(self):
        request = self.request_for(text="não sou Vegeta")
        self.assertIn("NAO e vegeta", bridge.identity_correction_hint(request))
        self.assertIn("nao e vegeta", bridge.enforce_logic_guards(request, "resposta"))
        self.assertIn("Sou Goku", bridge.enforce_logic_guards(self.request_for(text="quem é você?"), "resposta"))
        self.assertIn("nao piccolo", bridge.enforce_logic_guards(self.request_for(text="olá Piccolo"), "resposta"))
        self.assertIn("Estou aqui", bridge.enforce_logic_guards(self.request_for(text="onde está Goku?"), "resposta"))
        self.assertIn("Nao sei onde vegeta", bridge.enforce_logic_guards(self.request_for(text="onde está Vegeta?"), "resposta"))
        self.assertEqual(bridge.enforce_logic_guards(self.request, "Sou Vegeta."), "Sou Goku.")
        self.assertEqual(bridge.enforce_logic_guards(self.request, "Vamos treinar."), "Vamos treinar.")
        request = self.request_for(text="Vamos treinar combate com Gohan")
        self.assertEqual(bridge.enforce_logic_guards(request, "Vamos treinar."), "Vamos treinar.")

    def test_no_invented_family_and_shared_canon(self):
        request = self.request_for(personality_id="piccolo", bot_name="Piccolo")
        self.assertEqual(bridge.enforce_logic_guards(request, "Gohan e meu filho."), pt.RELATIONSHIPS[("piccolo", "gohan")])
        request = self.request_for(speaker_is_bot=True, speaker_personality_id="vegeta", speaker_name="Vegeta")
        self.assertIn(pt.LORE["vegeta"], bridge.build_instructions(request))

    def test_input_keeps_human_text_and_name(self):
        request = self.request_for(text="Olá, Goku! 100%", speaker_name="Player_100%")
        text = bridge.build_dialogue_input(request)
        self.assertIn("Olá, Goku! 100%", text)
        self.assertIn("Player_100%", text)
        self.assertIn("Responda como Goku", text)

    def test_requests_do_not_share_language(self):
        for code, phrase in (("portugues", "Somente portugues"), ("ingles", "English only"), ("espanol", "Solo espanol"), ("portugues", "Somente portugues")):
            self.assertIn(phrase, bridge.build_instructions(self.request_for(language=code)))


if __name__ == "__main__":
    unittest.main()
