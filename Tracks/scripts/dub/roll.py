# draws a piano roll of the arrangement (meta.json) for one section: who plays when
import json, sys
import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
M = json.load(open('meta.json')); OFF = M['off']; BARS = M['bars']
GROUPS = [('lead', ['bell', 'pluck', 'screech', 'vocal', 'iron', 'scr2'], '#ffcc00'), ('counter', ['marimba', 'hoover', 'pulse', 'sync', 'saw'], '#55ddff'),
          ('chords', ['pad', 'strings', 'drone', 'choir', 'mstab'], '#8866cc'), ('growls', ['yoi', 'robot', 'growl', 'tear', 'dropg', 'gun', 'grind'], '#ff5544'), ('sub', ['sub'], '#44cc66')]
def draw(sec, out):
    b0, b1 = OFF[sec], OFF[sec] + BARS[sec] * 4
    fig, (ax, dx) = plt.subplots(2, 1, figsize=(16, 8), gridspec_kw={'height_ratios': [5, 1]}, sharex=True)
    for label, names, col in GROUPS:
        first = True
        for n in names:
            for (beat, length, note, vel) in M['parts'].get(n, []):
                if b0 - 1e-6 <= beat < b1:
                    ax.barh(note, length, left=beat - b0, height=0.8, color=col, alpha=0.55 + 0.4 * vel / 127, label=label if first else None, edgecolor='k', linewidth=0.3); first = False
                    if label == 'growls': ax.text(beat - b0, note + 0.6, n, fontsize=6, color='#aa2211')
    for i, (n, col) in enumerate([('kick', 'k'), ('snare', '#cc2222'), ('hat', '#888888'), ('mhat', '#888888'), ('ohat', '#4488aa'), ('mohat', '#4488aa')]):
        xs = [beat - b0 for (beat, l, note, vel) in M['parts'].get(n, []) if b0 - 1e-6 <= beat < b1]
        dx.scatter(xs, [min(i, 3)] * len(xs), marker='|', s=160, color=col)
    dx.set_yticks([0, 1, 2, 3]); dx.set_yticklabels(['kick', 'snare', 'hat', 'open hat'])
    for bar in range(BARS[sec] + 1):
        ax.axvline(bar * 4, color='#444', lw=0.8); dx.axvline(bar * 4, color='#444', lw=0.8)
        for q in range(1, 4): ax.axvline(bar * 4 + q, color='#bbb', lw=0.3)
    ax.set_xlim(0, BARS[sec] * 4); ax.set_xticks([b * 4 for b in range(BARS[sec] + 1)]); ax.set_xticklabels(['bar %d' % b for b in range(BARS[sec] + 1)])
    ax.set_title('%s (beats %d-%d)' % (sec, b0, b1)); ax.legend(loc='upper right', fontsize=8, ncol=5); ax.grid(axis='y', lw=0.2)
    plt.tight_layout(); plt.savefig(out, dpi=62); plt.close()
if __name__ == '__main__':
    for sec in sys.argv[1:]: draw(sec, 'aud/roll_%s.png' % sec)
