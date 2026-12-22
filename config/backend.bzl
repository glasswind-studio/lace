"""String build flag rule for selecting Lace's window/renderer backend."""

BackendInfo = provider(
    doc = "Carries the selected Lace backend name.",
    fields = ["value"],
)

_ALLOWED_BACKENDS = ("dawn", "stub")

def _backend_flag_impl(ctx):
    value = ctx.build_setting_value
    if value not in _ALLOWED_BACKENDS:
        fail("Invalid //config:backend value '{}'; expected one of {}".format(
            value,
            _ALLOWED_BACKENDS,
        ))
    return BackendInfo(value = value)

backend_flag = rule(
    implementation = _backend_flag_impl,
    build_setting = config.string(flag = True),
)
