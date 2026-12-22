"""Resolve the two native hand poses for the DLL's GRP2 fitting pass."""

REST = '1/ITEM/HAND_BARE_REST.TRM'
RUN = '1/ITEM/HAND_BARE_RUN.TRM'


def recipe(source):
    """Use the source registrar so that both game files have pinned hashes."""
    return f'grips {source(REST)} {source(RUN)}'
