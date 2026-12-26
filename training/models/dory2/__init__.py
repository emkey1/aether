"""transformers port of NVIDIA's Dory2.0 (see README.md). Importing registers it."""

from .configuration_dory2 import Dory2Config
from .modeling_dory2 import Dory2ForCausalLM, Dory2Model, register

register()

__all__ = ["Dory2Config", "Dory2Model", "Dory2ForCausalLM", "register"]
