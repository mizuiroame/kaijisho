# SPDX-License-Identifier: AGPL-3.0-or-later
"""The names KaiDictionary shows for JMdict's codes and for the conjugations, in English and Spanish.

make_tags.py writes source/tagnames.c with the English; make_lang_es.py takes the Spanish."""

# Parts of speech.
POS = {
    "adj-f": ("noun before another", "sustantivo antepuesto"), "adj-i": ("i-adjective", "adjetivo en -i"),
    "adj-ix": ("i-adjective (yoi/ii)", "adjetivo en -i (yoi/ii)"), "adj-kari": ("kari adjective (archaic)", "adjetivo kari (arcaico)"),
    "adj-ku": ("ku adjective (archaic)", "adjetivo ku (arcaico)"), "adj-na": ("na-adjective", "adjetivo en -na"),
    "adj-nari": ("nari adjective (archaic)", "adjetivo nari (arcaico)"), "adj-no": ("noun with no", "sustantivo con no"),
    "adj-pn": ("pre-noun adjective", "adjetivo antepuesto"), "adj-shiku": ("shiku adjective (archaic)", "adjetivo shiku (arcaico)"),
    "adj-t": ("taru adjective", "adjetivo taru"), "adv": ("adverb", "adverbio"), "adv-to": ("adverb with to", "adverbio con to"),
    "aux": ("auxiliary", "auxiliar"), "aux-adj": ("auxiliary adjective", "adjetivo auxiliar"),
    "aux-v": ("auxiliary verb", "verbo auxiliar"), "conj": ("conjunction", "conjunción"), "cop": ("copula", "cópula"),
    "ctr": ("counter", "contador"), "exp": ("expression", "expresión"), "int": ("interjection", "interjección"),
    "n": ("noun", "sustantivo"), "n-adv": ("adverbial noun", "sustantivo adverbial"), "n-pr": ("proper noun", "nombre propio"),
    "n-pref": ("noun as a prefix", "sustantivo prefijo"), "n-suf": ("noun as a suffix", "sustantivo sufijo"),
    "n-t": ("noun of time", "sustantivo de tiempo"), "num": ("number", "número"), "pn": ("pronoun", "pronombre"),
    "pref": ("prefix", "prefijo"), "prt": ("particle", "partícula"), "suf": ("suffix", "sufijo"),
    "unc": ("unclassified", "sin clasificar"), "v-unspec": ("verb", "verbo"), "v1": ("ichidan verb", "verbo ichidan"),
    "v1-s": ("ichidan verb (kureru)", "verbo ichidan (kureru)"), "vi": ("intransitive", "intransitivo"),
    "vk": ("kuru verb", "verbo kuru"), "vn": ("irregular nu verb", "verbo irregular en nu"),
    "vr": ("irregular ru verb", "verbo irregular en ru"), "vs": ("takes suru", "con suru"), "vs-c": ("su verb (archaic)", "verbo su (arcaico)"),
    "vs-i": ("suru verb", "verbo suru"), "vs-s": ("suru verb (special)", "verbo suru (especial)"), "vt": ("transitive", "transitivo"),
    "vz": ("zuru verb", "verbo zuru"), "v5aru": ("godan verb (-aru)", "verbo godan (-aru)"),
    "v5k-s": ("godan verb (iku)", "verbo godan (iku)"), "v5r-i": ("godan verb (irregular ru)", "verbo godan (ru irregular)"),
    "v5u-s": ("godan verb (special u)", "verbo godan (u especial)"), "v5uru": ("godan verb (uru)", "verbo godan (uru)"),
}
for _end in ("b", "g", "k", "m", "n", "r", "s", "t", "u"):
    POS["v5" + _end] = ("godan verb", "verbo godan")
for _end in ("b", "g", "h", "k", "m", "n", "r", "s", "t"):
    POS["v4" + _end] = ("yodan verb (archaic)", "verbo yodan (arcaico)")
for _code in ("a-s", "b-k", "b-s", "d-k", "d-s", "g-k", "g-s", "h-k", "h-s", "k-k", "k-s", "m-k", "m-s", "n-s", "r-k", "r-s",
              "s-s", "t-k", "t-s", "w-s", "y-k", "y-s", "z-s"):
    POS["v2" + _code] = ("nidan verb (archaic)", "verbo nidan (arcaico)")

MISC = {
    "abbr": ("abbreviation", "abreviatura"), "arch": ("archaic", "arcaico"), "char": ("character", "personaje"),
    "chn": ("children's language", "lenguaje infantil"), "col": ("colloquial", "coloquial"), "company": ("company", "empresa"),
    "creat": ("creature", "criatura"), "dated": ("dated", "anticuado"), "dei": ("deity", "deidad"), "derog": ("derogatory", "despectivo"),
    "doc": ("document", "documento"), "euph": ("euphemism", "eufemismo"), "ev": ("event", "evento"), "fam": ("familiar", "familiar"),
    "fem": ("women's language", "lenguaje femenino"), "fict": ("fiction", "ficción"), "form": ("formal or literary", "formal o literario"),
    "given": ("given name", "nombre de pila"), "group": ("group", "grupo"), "hist": ("historical", "histórico"),
    "hon": ("honorific", "honorífico"), "hum": ("humble", "humilde"), "id": ("idiom", "modismo"), "joc": ("jocular", "jocoso"),
    "leg": ("legend", "leyenda"), "m-sl": ("manga slang", "jerga de manga"), "male": ("men's language", "lenguaje masculino"),
    "myth": ("mythology", "mitología"), "net-sl": ("Internet slang", "jerga de Internet"), "obj": ("object", "objeto"),
    "obs": ("obsolete", "obsoleto"), "on-mim": ("onomatopoeia", "onomatopeya"), "organization": ("organization", "organización"),
    "oth": ("other", "otro"), "person": ("person", "persona"), "place": ("place", "lugar"), "poet": ("poetic", "poético"),
    "pol": ("polite", "cortés"), "product": ("product", "producto"), "proverb": ("proverb", "proverbio"), "quote": ("quotation", "cita"),
    "rare": ("rare", "raro"), "relig": ("religion", "religión"), "sens": ("sensitive", "sensible"), "serv": ("service", "servicio"),
    "ship": ("ship", "barco"), "sl": ("slang", "jerga"), "station": ("railway station", "estación de tren"), "surname": ("surname", "apellido"),
    "uk": ("usually in kana", "normalmente en kana"), "unclass": ("unclassified name", "nombre sin clasificar"),
    "vulg": ("vulgar", "vulgar"), "work": ("work", "obra"), "X": ("rude", "grosero"), "yoji": ("four-kanji word", "palabra de cuatro kanji"),
}

DIALECTS = {
    "bra": "Brazilian", "hob": "Hokkaido", "ksb": "Kansai", "ktb": "Kantou", "kyb": "Kyoto", "kyu": "Kyuushuu", "nab": "Nagano",
    "osb": "Osaka", "rkb": "Ryuukyuu", "thb": "Touhoku", "tsb": "Tosa", "tsug": "Tsugaru",
}

FORMS = {
    "ateji": ("ateji", "ateji"), "ik": ("irregular kana", "kana irregular"), "iK": ("irregular kanji", "kanji irregular"),
    "io": ("irregular okurigana", "okurigana irregular"), "oK": ("old kanji", "kanji antiguo"), "rK": ("rare kanji", "kanji raro"),
    "sK": ("search only", "solo para buscar"), "gikun": ("special reading", "lectura especial"), "ok": ("old kana", "kana antiguo"),
    "rk": ("rare kana", "kana raro"), "sk": ("search only", "solo para buscar"),
}

FIELDS_ES = {
    "agric": "agricultura", "anat": "anatomía", "archeol": "arqueología", "archit": "arquitectura", "art": "arte", "astron": "astronomía",
    "audvid": "audiovisual", "aviat": "aviación", "baseb": "béisbol", "biochem": "bioquímica", "biol": "biología", "bot": "botánica",
    "boxing": "boxeo", "Buddh": "budismo", "bus": "negocios", "cards": "juegos de cartas", "chem": "química", "chmyth": "mitología china",
    "Christn": "cristianismo", "civeng": "ingeniería civil", "cloth": "ropa", "comp": "informática", "cryst": "cristalografía",
    "dent": "odontología", "ecol": "ecología", "econ": "economía", "elec": "electricidad", "electr": "electrónica", "embryo": "embriología",
    "engr": "ingeniería", "ent": "entomología", "figskt": "patinaje artístico", "film": "cine", "finc": "finanzas", "fish": "pesca",
    "food": "comida, cocina", "gardn": "jardinería", "genet": "genética", "geogr": "geografía", "geol": "geología", "geom": "geometría",
    "go": "go (juego)", "golf": "golf", "gramm": "gramática", "grmyth": "mitología griega", "hanaf": "hanafuda", "horse": "carreras de caballos",
    "internet": "Internet", "jpmyth": "mitología japonesa", "kabuki": "kabuki", "law": "derecho", "ling": "lingüística", "logic": "lógica",
    "MA": "artes marciales", "mahj": "mahjong", "manga": "manga", "math": "matemáticas", "mech": "ingeniería mecánica", "med": "medicina",
    "met": "meteorología", "mil": "militar", "min": "mineralogía", "mining": "minería", "motor": "automovilismo", "music": "música", "noh": "noh",
    "ornith": "ornitología", "paleo": "paleontología", "pathol": "patología", "pharm": "farmacología", "phil": "filosofía",
    "photo": "fotografía", "physics": "física", "physiol": "fisiología", "politics": "política", "print": "imprenta",
    "prowres": "lucha libre", "psy": "psiquiatría", "psyanal": "psicoanálisis", "psych": "psicología", "rail": "ferrocarriles",
    "rommyth": "mitología romana", "Shinto": "sintoísmo", "shogi": "shogi", "ski": "esquí", "sports": "deportes", "stat": "estadística",
    "stockm": "bolsa", "sumo": "sumo", "surg": "cirugía", "telec": "telecomunicaciones", "tradem": "marca", "tv": "televisión",
    "vet": "veterinaria", "vidg": "videojuegos", "zool": "zoología",
}
FIELDS_EN = {
    "agric": "agriculture", "anat": "anatomy", "archeol": "archeology", "archit": "architecture", "art": "art", "astron": "astronomy",
    "audvid": "audiovisual", "aviat": "aviation", "baseb": "baseball", "biochem": "biochemistry", "biol": "biology", "bot": "botany",
    "boxing": "boxing", "Buddh": "Buddhism", "bus": "business", "cards": "card games", "chem": "chemistry", "chmyth": "Chinese mythology",
    "Christn": "Christianity", "civeng": "civil engineering", "cloth": "clothing", "comp": "computing", "cryst": "crystallography",
    "dent": "dentistry", "ecol": "ecology", "econ": "economics", "elec": "electricity", "electr": "electronics", "embryo": "embryology",
    "engr": "engineering", "ent": "entomology", "figskt": "figure skating", "film": "film", "finc": "finance", "fish": "fishing",
    "food": "food, cooking", "gardn": "gardening", "genet": "genetics", "geogr": "geography", "geol": "geology", "geom": "geometry",
    "go": "go (game)", "golf": "golf", "gramm": "grammar", "grmyth": "Greek mythology", "hanaf": "hanafuda", "horse": "horse racing",
    "internet": "Internet", "jpmyth": "Japanese mythology", "kabuki": "kabuki", "law": "law", "ling": "linguistics", "logic": "logic",
    "MA": "martial arts", "mahj": "mahjong", "manga": "manga", "math": "mathematics", "mech": "mechanical engineering", "med": "medicine",
    "met": "meteorology", "mil": "military", "min": "mineralogy", "mining": "mining", "motor": "motorsport", "music": "music", "noh": "noh",
    "ornith": "ornithology", "paleo": "paleontology", "pathol": "pathology", "pharm": "pharmacology", "phil": "philosophy",
    "photo": "photography", "physics": "physics", "physiol": "physiology", "politics": "politics", "print": "printing",
    "prowres": "professional wrestling", "psy": "psychiatry", "psyanal": "psychoanalysis", "psych": "psychology", "rail": "railways",
    "rommyth": "Roman mythology", "Shinto": "Shinto", "shogi": "shogi", "ski": "skiing", "sports": "sports", "stat": "statistics",
    "stockm": "stock market", "sumo": "sumo", "surg": "surgery", "telec": "telecommunications", "tradem": "trademark", "tv": "television",
    "vet": "veterinary", "vidg": "video games", "zool": "zoology",
}
FIELDS = {code: (name, FIELDS_ES[code]) for code, name in FIELDS_EN.items()}

# Yomitan's transforms that aren't a Japanese ending already.
TRANSFORMS = {
    "-た": ("past", "pasado"), "-て": ("te form", "forma te"), "-ます": ("polite", "cortés"), "negative": ("negative", "negativo"),
    "causative": ("causative", "causativo"), "short causative": ("short causative", "causativo breve"), "passive": ("passive", "pasivo"),
    "potential": ("potential", "potencial"), "potential or passive": ("potential or passive", "potencial o pasivo"),
    "imperative": ("imperative", "imperativo"), "continuative": ("stem", "raíz"), "volitional": ("volitional", "volitivo"),
    "volitional slang": ("volitional (slang)", "volitivo (jerga)"), "-ば": ("if (ba)", "si (ba)"), "-たら": ("if (tara)", "si (tara)"),
    "-たり": ("and such (tari)", "entre otras (tari)"), "-たい": ("want to", "querer"), "-いる": ("ongoing", "en curso"),
    "-そう": ("seems", "parece"), "-すぎる": ("too much", "demasiado"), "-過ぎる": ("too much", "demasiado"), "-く": ("adverb", "adverbio"),
    "-さ": ("noun (-sa)", "sustantivo (-sa)"), "n-slang": ("n (slang)", "n (jerga)"),
    "imperative negative slang": ("don't (slang)", "no lo hagas (jerga)"),
    "kansai-ben negative": ("Kansai negative", "negativo de Kansai"), "kansai-ben -て": ("Kansai te form", "forma te de Kansai"),
    "kansai-ben -た": ("Kansai past", "pasado de Kansai"), "kansai-ben -たら": ("Kansai if (tara)", "si (tara) de Kansai"),
    "kansai-ben -たり": ("Kansai tari", "tari de Kansai"), "kansai-ben -く": ("Kansai adverb", "adverbio de Kansai"),
    "kansai-ben adjective -て": ("Kansai te form", "forma te de Kansai"),
    "kansai-ben adjective negative": ("Kansai negative", "negativo de Kansai"),
}

TAGS = {**POS, **MISC, **FORMS, **FIELDS, **{code: (f"{name} dialect", f"dialecto de {name}") for code, name in DIALECTS.items()}}
TAGS["bra"] = ("Brazilian", "brasileño")


def spanish() -> dict[str, str]:
    return {en: es for en, es in [*TAGS.values(), *TRANSFORMS.values()]}
