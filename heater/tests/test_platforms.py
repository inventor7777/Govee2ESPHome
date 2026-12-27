"""Exercise platform model resolution without requiring an ESPHome build runtime."""
import ast
from pathlib import Path
from types import SimpleNamespace
import unittest

ROOT = Path(__file__).resolve().parents[1] / "components" / "govee_heater"


class Invalid(ValueError):
    def __init__(self, message, path=None):
        super().__init__(message)
        self.path = path


def load_validation(full_config):
    tree = ast.parse((ROOT / "__init__.py").read_text())
    functions = {"validate_model_options", "hub_config", "validate_platform"}
    constants = {"MODEL_FEATURES", "CONF_GOVEE_HEATER_ID"}
    nodes = [node for node in tree.body
             if (isinstance(node, ast.FunctionDef) and node.name in functions)
             or (isinstance(node, ast.Assign)
                 and any(isinstance(target, ast.Name) and target.id in constants
                         for target in node.targets))]
    namespace = {"cv": SimpleNamespace(Invalid=Invalid),
                 "fv": SimpleNamespace(full_config=SimpleNamespace(get=lambda: full_config))}
    exec(compile(ast.Module(body=nodes, type_ignores=[]), "__init__.py", "exec"), namespace)
    return namespace["validate_platform"]


class FullConfig(dict):
    def get_path_for_id(self, parent_id):
        return ["govee_heater", parent_id, "id"]

    def get_config_for_path(self, config_path):
        return self[config_path[0]][config_path[1]]


class PlatformValidationTest(unittest.TestCase):
    def test_resolves_parent_model_for_codegen(self):
        for model in ("H7131", "H7134"):
            group = {"platform": "govee_heater", "govee_heater_id": "heater"}
            full = FullConfig(govee_heater={"heater": {"model": model}}, number=[group])
            self.assertIs(load_validation(full)("number")(group), group)
            self.assertEqual(group["_model"], model)

    def test_rejects_model_specific_entities_after_split(self):
        for model, key, domain in (("H7131", "display_visible", "binary_sensor"),
                                   ("H7134", "display_temporarily_awake", "binary_sensor"),
                                   ("H7134", "panel_interaction", "event")):
            group = {"platform": "govee_heater", "govee_heater_id": "heater", key: {}}
            full = FullConfig(govee_heater={"heater": {"model": model}}, **{domain: [group]})
            with self.assertRaisesRegex(Invalid, "not implemented"):
                load_validation(full)(domain)(group)

    def test_aliases_and_duplicate_groups_still_rejected(self):
        group = {"platform": "govee_heater", "govee_heater_id": "heater",
                 "display_auto_off": {}, "display_sleep": {}}
        full = FullConfig(govee_heater={"heater": {"model": "H7131"}}, switch=[group])
        with self.assertRaisesRegex(Invalid, "Use only one"):
            load_validation(full)("switch")(group)
        full["switch"].append(group.copy())
        with self.assertRaisesRegex(Invalid, "Only one switch platform group"):
            load_validation(full)("switch")(group)

    def test_codegen_does_not_depend_on_final_validation_context(self):
        for platform in ROOT.glob("*.py"):
            tree = ast.parse(platform.read_text())
            for node in tree.body:
                if isinstance(node, ast.AsyncFunctionDef) and node.name == "to_code":
                    self.assertNotIn("hub_config", {child.id for child in ast.walk(node)
                                                   if isinstance(child, ast.Name)}, platform.name)


if __name__ == "__main__":
    unittest.main()
