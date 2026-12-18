"""Append owned national species without renumbering local save slots 1..395.

regions.csv is a snapshot derived from PokeAPI/pokeapi data/v2/csv
(pokemon_species, pokemon_stats, types, pokemon_types and pokemon_evolution).
Only IDs present in the user's TPK2 set are included. Non-level evolutions
use level equivalents as in dex_data. Missing parents and Sylveon (the
legacy Eevee dialog has five choices) remain obtainable directly.
"""
import csv
from pathlib import Path

with Path(__file__).with_name('regions.csv').open() as f:
    ROWS = list(csv.DictReader(f))
NATIONAL = [*range(387), 656, 657, 658, *range(650, 656)] + [int(r['national']) for r in ROWS]
LOCAL = {n: i for i, n in enumerate(NATIONAL)}
assert len(NATIONAL) == len(LOCAL) == 985


def extend(dex, stats, types, names, rare, legends, extra, accents):
    colors = dict(zip('normal fire water grass electric ice fighting poison ground psychic bug rock ghost dragon dark steel flying fairy'.split(),
                      'normal fuego agua planta electrico hielo lucha veneno tierra psiquico bicho roca fantasma dragon siniestro acero normal normal'.split()))
    children = {}
    for r in ROWS:
        if int(r['parent']):
            a, b = LOCAL[int(r['parent'])], LOCAL[int(r['national'])]
            level = int(r['level'])
            if a <= 395 or a in children:
                extra.append((a, b, level, 'LEVEL'))
            else:
                children[a] = (b, level)
    for r in ROWS:
        i = LOCAL[int(r['national'])]
        name = r['name'].upper()
        dex.append((i, r['name'], name, colors[r['type1']], *children.get(i, (0, 0))))
        stats[i] = tuple(int(r[k]) for k in ('hp', 'atk', 'def', 'spe'))
        names[i] = (name,) * 6
        types[i] = (r['type1'], r['type2'] or None)
        if r['rarity'] == 'rare':
            rare.add(i)
        elif r['rarity'] == 'legend':
            legends.add(i)
