"""Check model capability rules without importing an ESPHome build runtime."""
import ast
from pathlib import Path
from types import SimpleNamespace

source = Path(__file__).resolve().parents[1] / "components/govee_heater/__init__.py"
tree = ast.parse(source.read_text())
selected = []
for node in tree.body:
    if isinstance(node, ast.FunctionDef) and node.name == "validate_model_options":
        selected.append(node)
    elif isinstance(node, ast.Assign) and any(isinstance(t, ast.Name) and t.id == "MODEL_FEATURES" for t in node.targets):
        selected.append(node)
class Invalid(ValueError):
    def __init__(self, message, path):
        super().__init__(message)
        self.path = path
namespace = {"cv": SimpleNamespace(Invalid=Invalid)}
exec(compile(ast.Module(body=selected, type_ignores=[]), str(source), "exec"), namespace)
validate = namespace["validate_model_options"]
for model, supported, unsupported in (
    ("H7131", ("display_temporarily_awake", "panel_interaction"), ("display_visible",)),
    ("H7134", ("display_visible",), ("display_temporarily_awake", "panel_interaction")),
):
    for key in supported:
        config = {"model": model, key: {}}
        assert validate(config) is config
    for key in unsupported:
        try:
            validate({"model": model, key: {}})
        except Invalid as error:
            assert error.path == [key] and "not implemented" in str(error)
        else:
            raise AssertionError(f"{model}/{key} accepted")
    for alias in ("display_auto_off", "display_sleep"):
        validate({"model": model, alias: {}})
    try:
        validate({"model": model, "display_auto_off": {}, "display_sleep": {}})
    except Invalid as error:
        assert "Use only one" in str(error)
    else:
        raise AssertionError("Duplicate display switches accepted")
print("Heater model capability validation passed")
