"""The notice of notice.py for the night: its paper gives back a little light of its own, so that it can be read whatever the lamps do (`modern.film` over the crane)."""
import notice
import towerdoor

SIDE = 512


def build(M):
    notice.build(M, glow=.11)
