# Copyright 2026 the Aether project. Licensed under the Apache License, Version 2.0.
"""Configuration of NVIDIA's Dory2.0 looped hybrid model, for transformers.

The field names are those of the published checkpoint's ``config.json``
(``model_type`` ``dory2``), which this class reads unchanged. The semantics follow
vLLM's Dory2.0 implementation (``vllm/transformers_utils/configs/dory2.py`` in the
``dory2-rebase-20261103`` branch of the vLLM fork the model card names).

Extra fields of this port, none of them in the checkpoint:

* ``gdp_backend``: ``"fla"`` (default; flash-linear-attention's chunked gated delta
  rule, trainable) or ``"naive"`` (a token-by-token fp32 recurrence written after vLLM's
  decode kernel; slow, for checking).
"""

try:  # transformers >= 5
    from transformers import PreTrainedConfig as _BaseConfig
except ImportError:  # transformers 4.x
    from transformers import PretrainedConfig as _BaseConfig


DORY2_LAYER_TYPES = ("linear_attention", "full_attention", "mlp")
_DEFAULT_PATTERN = "M-M-M*-M-M-M*-M-M-M*-M-M-M*-M-M-M*-M-M-M-M*-M-M-M-M-"


class Dory2Config(_BaseConfig):
    model_type = "dory2"
    keys_to_ignore_at_inference = ["past_key_values"]

    def __init__(
        self,
        vocab_size=131072,
        hidden_size=3072,
        num_hidden_layers=52,
        layer_types=None,
        n_input_layers=14,
        n_recurrent_layers=24,
        n_output_layers=14,
        n_recurrent_loops=4,
        recurrent_kv_cache_mode="per_loop",
        num_attention_heads=24,
        num_key_value_heads=8,
        head_dim=128,
        intermediate_size=12288,
        hidden_act="relu2",
        linear_num_value_heads=96,
        linear_value_head_dim=32,
        linear_num_key_heads=8,
        linear_key_head_dim=64,
        linear_conv_kernel_dim=4,
        linear_num_householder=3,
        loop_conditioning_hidden_size=256,
        loop_conditioning_max_loops=4,
        loop_adapter_rank=256,
        loop_input_mixing=True,
        rms_norm_eps=1e-5,
        max_position_embeddings=262144,
        tie_word_embeddings=False,
        bos_token_id=1,
        eos_token_id=11,
        pad_token_id=11,
        gdp_backend="fla",
        **kwargs,
    ):
        if layer_types is None:
            kinds = {"M": "linear_attention", "*": "full_attention", "-": "mlp"}
            layer_types = [kinds[c] for c in _DEFAULT_PATTERN]
        self.vocab_size = vocab_size
        self.hidden_size = hidden_size
        self.num_hidden_layers = num_hidden_layers
        self.n_input_layers = n_input_layers
        self.n_recurrent_layers = n_recurrent_layers
        self.n_output_layers = n_output_layers
        self.n_recurrent_loops = n_recurrent_loops
        self.recurrent_kv_cache_mode = recurrent_kv_cache_mode
        self.num_attention_heads = num_attention_heads
        self.num_key_value_heads = num_key_value_heads
        self.head_dim = head_dim
        self.intermediate_size = intermediate_size
        self.hidden_act = hidden_act
        self.linear_num_value_heads = linear_num_value_heads
        self.linear_value_head_dim = linear_value_head_dim
        self.linear_num_key_heads = linear_num_key_heads
        self.linear_key_head_dim = linear_key_head_dim
        self.linear_conv_kernel_dim = linear_conv_kernel_dim
        self.linear_num_householder = linear_num_householder
        self.loop_conditioning_hidden_size = loop_conditioning_hidden_size
        self.loop_conditioning_max_loops = loop_conditioning_max_loops
        self.loop_adapter_rank = loop_adapter_rank
        self.loop_input_mixing = loop_input_mixing
        self.rms_norm_eps = rms_norm_eps
        self.max_position_embeddings = max_position_embeddings
        self.gdp_backend = gdp_backend
        super().__init__(
            bos_token_id=bos_token_id,
            eos_token_id=eos_token_id,
            pad_token_id=pad_token_id,
            tie_word_embeddings=tie_word_embeddings,
            **kwargs,
        )
        # Set after the base __init__: transformers 5 validates layer_types there
        # against attention kinds only, and Dory2.0 also has "mlp" sublayers.
        self.layer_types = list(layer_types)
        self._validate_dory2()

    def validate(self):
        # transformers 5 (save_pretrained) runs the base validators; replace its
        # layer_types check, which knows attention kinds only, with Dory2.0's.
        for validator in getattr(type(self), "__class_validators__", []):
            if validator.__name__ != "validate_layer_type":
                validator(self)
        self._validate_dory2()

    def _validate_dory2(self):
        if len(self.layer_types) != self.num_hidden_layers:
            raise ValueError("layer_types must have num_hidden_layers entries")
        if set(self.layer_types) - set(DORY2_LAYER_TYPES):
            raise ValueError("Dory2.0 layers are linear_attention, full_attention or mlp")
        parts = (self.n_input_layers, self.n_recurrent_layers, self.n_output_layers)
        if min(parts) < 0 or sum(parts) != self.num_hidden_layers:
            raise ValueError("Dory2.0 layer partitions must sum to num_hidden_layers")
        if self.hidden_act != "relu2":
            raise ValueError("Dory2.0 requires hidden_act relu2")
        if self.gdp_backend not in ("fla", "naive"):
            raise ValueError("gdp_backend must be 'fla' or 'naive'")
