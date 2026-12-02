# the factory presets, read from the plug-in's source: name -> (index, {parameter: value})
import re
SRC = '/home/user/Qr2/SkweepyCheep/Source/FactoryPresets.h'
def load():
    s = open(SRC).read()
    heads = [(m.start(), m.group(1)) for m in re.finditer(r'^\s*\{ "([^"]+)",\s*(?://.*)?$', s, re.M)]
    out = {}
    for i, (pos, name) in enumerate(heads):
        body = s[pos:heads[i + 1][0]] if i + 1 < len(heads) else s[pos:]
        vals = {k: float(v) for k, v in re.findall(r'\{ "(\w+)", (-?[\d.]+)f? \}', body)}
        out[name] = (i, vals)
    return out
if __name__ == '__main__':
    P = load()
    use = '''Seventies Strings|Clavinet|Funk Slap Bass|Wurly|Brass Section|Trap 808|FM Bell|Choir Ooh|Whistle|Synth Pop Bass|Juno Pad|FM Chime|Jump Brass|Sync Lead|Reese Bass|Rhodes Mk1|Hoover|Siren|Minimoog Bass|Gospel Organ|Talkbox Lead|Solina|Wobble Sub|FM Growl|Vowel Yoi|Metal Screech|Sine Wobble|Kick Drum|Snare|Hand Clap|Hi-Hat|Cowbell|Console 16|8-Bit Chip|Robot Talk Lead|M1 House Organ|FM House Bass|FM Piano|House Brass Hit|Acid 303|Tape Flute|Fretless|Moog Lead|PWM Strings|Theremin|Supersaw Lead|Future Pluck|Deep Vocal Synth|Deep Sub|Kalimba|G-Funk Whine|Rubber Bass|DX7 E.Piano|Vibraphone|Bassist|PPG Wave|CZ Phase Lead|Prophet Sync|FM Brass'''.split('|')
    print(len(use), len(set(use)))
    for n in use:
        i, v = P[n]
        keys = ['octave', 'glideMode', 'glide', 'lfoOn', 'lfoSync', 'lfoRate', 'ampAttack', 'ampRelease', 'delayOn', 'delayTime', 'osc3Semis', 'filterType', 'cutoff', 'dynamics', 'gain']
        print('%3d %-18s' % (i, n), ' '.join('%s=%g' % (k.replace('amp', '').replace('glideMode', 'gm')[:7], v[k]) for k in keys if k in v))
