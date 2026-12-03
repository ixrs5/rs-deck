import unittest

from rsdeck.config import default_config, normalize_config
from rsdeck.runner import _virtual_key
from rsdeck.logo import OLED_BYTES, logo_transfer_frames


class ConfigurationTests(unittest.TestCase):
    def test_default_profiles_have_sixteen_actions(self):
        config = default_config()
        self.assertEqual([p["name"] for p in config["profiles"]], [
            "Default", "Adobe Premiere Pro", "Adobe Photoshop", "OBS Studio"
        ])
        for profile in config["profiles"]:
            self.assertEqual(len(profile["actions"]), 16)

    def test_normalize_pads_short_action_lists(self):
        config = normalize_config({
            "profiles": [{"id": "default", "name": "Default", "actions": [
                {"type": "hotkey", "value": "CTRL+S"}
            ]}]
        })
        actions = config["profiles"][0]["actions"]
        self.assertEqual(len(actions), 16)
        self.assertEqual(actions[0]["type"], "hotkey")
        self.assertEqual(actions[0]["value"], "CTRL+S")
        self.assertEqual(actions[0]["logo_bitmap"], "")
        self.assertEqual(actions[1]["type"], "none")
        self.assertEqual(actions[1]["logo_name"], "")

    def test_unknown_action_type_is_disabled(self):
        config = normalize_config({
            "profiles": [{"id": "default", "name": "Default", "actions": [
                {"type": "run-anything", "value": "x"}
            ]}]
        })
        self.assertEqual(config["profiles"][0]["actions"][0]["type"], "none")
        self.assertEqual(config["profiles"][0]["actions"][0]["value"], "x")
        self.assertEqual(config["profiles"][0]["actions"][0]["logo_bitmap"], "")

    def test_uploaded_logo_is_preserved_in_configuration(self):
        import base64
        encoded = base64.b64encode(bytes(1024)).decode("ascii")
        config = normalize_config({
            "profiles": [{"id": "default", "name": "Default", "actions": [
                {"type": "url", "value": "https://youtube.com", "logo_bitmap": encoded, "logo_name": "youtube.png"}
            ]}]
        })
        action = config["profiles"][0]["actions"][0]
        self.assertEqual(action["logo_bitmap"], encoded)
        self.assertEqual(action["logo_name"], "youtube.png")


class HotkeyTokenTests(unittest.TestCase):
    def test_requested_hotkey_tokens_are_supported(self):
        for token in ("CTRL", "SHIFT", "ALT", "S", "F1", "F5"):
            self.assertIsInstance(_virtual_key(token), int)

    def test_unknown_key_is_rejected(self):
        with self.assertRaises(ValueError):
            _virtual_key("NO_SUCH_KEY")


class OledLogoProtocolTests(unittest.TestCase):
    def test_bitmap_is_sent_in_frames_below_firmware_limit(self):
        frames = list(logo_transfer_frames(bytes(OLED_BYTES)))
        self.assertEqual(frames[0], "LOGO_BEGIN|1|1600|22")
        self.assertEqual(frames[-1], "LOGO_END|1")
        self.assertEqual(len(frames), 24)
        self.assertTrue(all(len(frame) < 160 for frame in frames))

    def test_invalid_bitmap_size_is_rejected(self):
        with self.assertRaises(ValueError):
            list(logo_transfer_frames(b"too small"))


if __name__ == "__main__":
    unittest.main()
