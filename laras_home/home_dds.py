"""Source-only recipes for the four Home DDS pictures built by src/home_dds.h.

The native CPU BC7 encoder replaces developer-side texconv. The hashes below
are the native results, distinct from the reference build's GPU output.
"""
import json
from pathlib import Path

NATIVE_SHA256 = {
    'TEX/1188.DDS': 'fa8e843032d41f9ac8b874699f366ea8097409f36402458a47cbb282657f1bbd',
    'TEX/1204.DDS': '6c36a733366287631a923374c6b8e4f74878ac7baa8d6bb5a5cc5e258e28407a',
    'TEX/1205.DDS': '5e8739bd95a6697a0e4d938beb9be5daa26b17ed1c27e35d298fb3f8c19a03ed',
    'TEX/1206.DDS': 'e2e48621f8f1d444825965db8a19b8d850adc62500c906b1d57643bc3d14edd1',
}


def recipe(name, source):
    """Resolve inputs in assembly order through the compiler's SHA-256 gate."""
    digest = NATIVE_SHA256[name]
    catalog = json.loads(Path(__file__).with_name('home_assets.json').read_text(encoding='utf8'))
    inputs = catalog['dependencies'][name]
    tile = int(Path(name).stem)
    if len(inputs) != {1188: 1, 1204: 4, 1205: 4, 1206: 7}[tile]:
        raise ValueError('wrong DDS source count for '+name)
    return ' '.join(['dds', str(tile), str(len(inputs)), *(str(source(p)) for p in inputs)]), digest
