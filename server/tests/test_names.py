"""names.py must give the same answers as the game's NameFilter (cases copied from tests/presets_test.cpp)."""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from mvr_server import names  # noqa: E402


class NameRules(unittest.TestCase):
    def test_same_cases_as_the_game(self):
        c = names.check
        for ok in ("Mario", "Swift Koopa 42", "  Luigi  ", "Anton99", "Player1234"):
            self.assertTrue(c(ok)[0], ok)
        for bad, why in (("ab", "length"), ("a very long name indeed", "length"), ("   ", "length"), ("hi!!", "characters"),
                         ("me@x.com", "characters"), ("a_b", "characters"), ("wwwcool", "link"), ("http fun", "link"),
                         ("Player12345", "digits")):
            self.assertEqual(c(bad), (False, why), bad)
        for bad in ("sh1t", "5h1t head", "F u c k", "fuuuck", "n1gg4", "N1ntendo", "Neo Arc", "AntonRetro", "Admin Bob", "Bob Staff",
                    "moderator", "Official", "Shit Head", "ShitHead", "s h i t", "Cum42", "cooon", "Nazi", "Admin1", "Mod", "Staff Bob",
                    "Nintendo"):
            self.assertFalse(c(bad)[0], bad)
        for ok in ("Connor", "Conan", "Falcon", "Bacon", "Icon", "Contra", "Document", "Cucumber", "Torpedo", "Montenegro", "Therapist",
                   "Spicy", "Hospice", "Shiitake", "Much Ink", "Staffordshire", "Officially", "Cassandra", "Mario Bassist", "Sussex",
                   "Scunthorpe", "Classic", "Dickson", "Assam", "Bassett", "Analyst", "Grape", "Cockpit", "Essex", "Con", "Toadette",
                   "Koopa Troopa", "Princess Peach", "Donkey Kong", "Wario64", "Waluigi", "Modern Art", "Model Maker", "Adminton",
                   "Peacock", "Negro", "Il Negro"):
            self.assertTrue(c(ok)[0], ok)
        self.assertEqual(names.normalise("Sh1iit_Hea-d"), "shithead")
        self.assertEqual(names.normalise("Hello World"), "heloworld")

    def test_creator_for_upload(self):
        self.assertEqual(names.creator_for_upload("Anton", "Pixelcraftian"), "Anton")
        self.assertEqual(names.creator_for_upload("Nintendo", "Pixelcraftian"), "Pixelcraftian")
        self.assertEqual(names.creator_for_upload("Nintendo", ""), "Player")
        self.assertEqual(names.creator_for_upload(None, None), "Player")


if __name__ == "__main__":
    unittest.main()
