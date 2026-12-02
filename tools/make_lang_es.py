#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Writes assets/lang_es.txt (neutral Latin American Spanish) from the pairs below and tag_texts.py:

    python3 -I tools/make_lang_es.py, then tools/lang_check.py assets/lang_es.txt"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import tag_texts  # noqa: E402

PAIRS = {
    '%d MB: A downloads':
        '%d MB: A la descarga',
    '%d of %d MB':
        '%d de %d MB',
    '%d of %d MB: A cancels':
        '%d de %d MB: A cancela',
    '[A] Choose  [B] Stop the download':
        '[A] Elegir  [B] Detener la descarga',
    '[A] Download  [ZL][ZR] Tabs  [+] Menu':
        '[A] Descargar  [ZL][ZR] Pestañas  [+] Menú',
    '[B] Cancel  [ZL][ZR] Tabs  [+] Menu':
        '[B] Cancelar  [ZL][ZR] Pestañas  [+] Menú',
    'A looks and downloads':
        'A busca y descarga',
    'A looks now':
        'A busca ahora',
    'Asks GitHub whether there are newer dictionary files. Nothing else is sent.':
        'Pregunta a GitHub si hay archivos del diccionario más nuevos. No se envía nada más.',
    'Download':
        'Descargar',
    'Download the dictionary':
        'Descargar el diccionario',
    'Download the dictionary (%d MB)':
        'Descargar el diccionario (%d MB)',
    'Downloading the dictionary...':
        'Descargando el diccionario...',
    "Gets the newer files, checked against GitHub's SHA-256. B stops it.":
        'Baja los archivos más nuevos, comprobados con el SHA-256 de GitHub. B la detiene.',
    'GitHub has no dictionary files for this version yet.':
        'GitHub todavía no tiene archivos del diccionario para esta versión.',
    'KaiJisho %s is out and needs new dictionary files: get KaiJisho.nro from its GitHub page (github.com/mizuiroame/kaijisho); it then downloads them. This version keeps working until then.':
        'Salió KaiJisho %s y necesita archivos del diccionario nuevos: descarga KaiJisho.nro de su página de GitHub (github.com/mizuiroame/kaijisho); después los descarga sola. Esta versión sigue funcionando hasta entonces.',
    'Look for new data':
        'Buscar datos nuevos',
    'None for this version yet':
        'Todavía no hay para esta versión',
    'Nothing new':
        'Nada nuevo',
    'Of %s: Download gets it':
        'Del %s: Descargar lo baja',
    'The converted files are under CC BY-SA 4.0 (its text: creativecommons.org/licenses/by-sa/4.0). Conjugation rules: Yomitan, (c) Yomitan Authors, GPL 3.0 or later. Character data: Unicode, Inc. (Unicode License V3).':
        'Los archivos convertidos están bajo CC BY-SA 4.0 (su texto: creativecommons.org/licenses/by-sa/4.0). Reglas de conjugación: Yomitan, (c) Yomitan Authors, GPL 3.0 o posterior. Datos de caracteres: Unicode, Inc. (Unicode License V3).',
    "The dictionary couldn't be downloaded.":
        'No se pudo descargar el diccionario.',
    "The dictionary couldn't be written to the SD card: nothing was changed.":
        'No se pudo escribir el diccionario en la tarjeta SD: no se cambió nada.',
    'The dictionary is up to date.':
        'El diccionario está al día.',
    "The dictionary's file was damaged or wrong: nothing was changed.":
        'El archivo del diccionario llegó dañado o no es el correcto: no se cambió nada.',
    'The download was cancelled: nothing was changed.':
        'Se canceló la descarga: no se cambió nada.',
    "The new dictionary couldn't be put in place on the SD card.":
        'No se pudo poner el diccionario nuevo en la tarjeta SD.',
    'The new dictionary is in place.':
        'El diccionario nuevo ya está listo.',
    "There isn't enough room on the SD card for the dictionary.":
        'No hay espacio suficiente en la tarjeta SD para el diccionario.',
    "There's a newer dictionary: Download gets it.":
        'Hay un diccionario más nuevo: Descargar lo baja.',
    "There's a newer dictionary: Settings > Data downloads it.":
        'Hay un diccionario más nuevo: Configuración > Datos lo descarga.',
    "%s is for an older KaiJisho. Get the data zip of KaiJisho %s at %s and copy its files to %s":
        "%s es para un KaiJisho más viejo. Descarga el zip de datos de KaiJisho %s de %s y copia sus archivos a %s",
    "%s is for a newer KaiJisho. Update the app, or get the data zip of KaiJisho %s, at %s. The files go to %s":
        "%s es para un KaiJisho más nuevo. Actualiza la app o descarga el zip de datos de KaiJisho %s, en %s. Los archivos van en %s",
    "This dictionary is from another version.": "Este diccionario es de otra versión.",
    "The example sentences' file is from another version of KaiJisho: they won't be shown.":
        "El archivo de oraciones de ejemplo es de otra versión de KaiJisho: no se mostrarán.",
    "[A] Choose  [R] Kanji found  [X] Clear  [Y] By reading  [-] Write  [ZL][ZR] Tabs  [+] Menu":
        "[A] Elegir  [R] Encontrados  [X] Limpiar  [Y] Por lectura  [-] Escribir  [ZL][ZR] Pestañas  [+] Menú",
    "[A] Open  [L] Components  [X] Clear  [Y] By reading  [-] Write  [ZL][ZR] Tabs  [+] Menu":
        "[A] Abrir  [L] Componentes  [X] Limpiar  [Y] Por lectura  [-] Escribir  [ZL][ZR] Pestañas  [+] Menú",
    "[A] Open  [X] Words with it  [L] Paper  [Y] Clear  [-] Components  [ZL][ZR] Tabs":
        "[A] Abrir  [X] Palabras con él  [L] Papel  [Y] Limpiar  [-] Componentes  [ZL][ZR] Pestañas",
    "[A] Hold to draw  [X] Undo  [Y] Clear  [R] Kanji found  [-] Components  [ZL][ZR] Tabs":
        "[A] Mantener para escribir  [X] Deshacer  [Y] Limpiar  [R] Encontrados  [-] Componentes  [ZL][ZR] Pestañas",
    "Write a kanji or a kana": "Escribe un kanji o un kana",
    "Write": "Escribir",
    "Undo": "Deshacer",
    "With a finger, or with the left stick while holding A": "Con el dedo, o con el stick izquierdo manteniendo A",
    "%d strokes": "%d trazos",
    "12-hour": "12 horas",
    "24-hour": "24 horas",
    "[<>] Change  [A] Choose  [B] Back": "[<>] Cambiar  [A] Elegir  [B] Atrás",
    "[^v] Scroll  [<>] Link  [A] Open link  [X] Favorite  [L][R] Word  [Y] Search  [B] Back  [+] Menu":
        "[^v] Desplazar  [<>] Enlace  [A] Abrirlo  [X] Favorito  [L][R] Palabra  [Y] Buscar  [B] Atrás  [+] Menú",
    "[^v] Word  [RS] Scroll  [A] Open  [X] Strokes again  [Y] Search  [B] Back  [+] Menu":
        "[^v] Palabra  [RS] Desplazar  [A] Abrir  [X] Repetir trazos  [Y] Buscar  [B] Atrás  [+] Menú",
    "[A] Choose  [B] Back": "[A] Elegir  [B] Atrás",
    "[A] Choose  [B] Close": "[A] Elegir  [B] Cerrar",
    "[A] Choose  [B] Close  [+] Exit": "[A] Elegir  [B] Cerrar  [+] Salir",
    "[A] Open  [B] Close": "[A] Abrir  [B] Cerrar",
    "[A] Open  [RS] Page  [X] Remove  [-] Order  [Y] Search  [ZL][ZR] Tabs  [+] Menu":
        "[A] Abrir  [RS] Página  [X] Quitar  [-] Orden  [Y] Buscar  [ZL][ZR] Pestañas  [+] Menú",
    "[A] Open  [RS] Page  [X] Remove  [Y] Search  [ZL][ZR] Tabs  [+] Menu": "[A] Abrir  [RS] Página  [X] Quitar  [Y] Buscar  [ZL][ZR] Pestañas  [+] Menú",
    "[A] Open  [RS] Page  [Y] Search  [X] Favorite  [L][R] Language  [ZL][ZR] Tabs  [+] Menu":
        "[A] Abrir  [RS] Página  [Y] Buscar  [X] Favorito  [L][R] Idioma  [ZL][ZR] Pestañas  [+] Menú",
    "[B] Back": "[B] Atrás",
    "A Japanese dictionary for Switch 2 homebrew, by Mizuiro. Free software under the GNU AGPL 3.0 or later.":
        "Un diccionario japonés para homebrew de Switch 2, por Mizuiro. Software libre bajo la GNU AGPL 3.0 o posterior.",
    "A list of words couldn't be read from the SD card.": "No se pudo leer una lista de palabras de la tarjeta SD.",
    "A meaning": "Un significado",
    "A new search": "Una búsqueda nueva",
    "A reading, in kana or romaji": "Una lectura, en kana o romaji",
    "About": "Acerca de",
    "Accent color": "Color de acento",
    "Added to favorites.": "Agregada a favoritos.",
    "After copying files to the folder.": "Después de copiar archivos a la carpeta.",
    "Amber": "Ámbar",
    "Another file": "Otro archivo",
    "Back": "Atrás",
    "Blue": "Azul",
    "By reading": "Por lectura",
    "Cancel": "Cancelar",
    "Choose the components of a kanji": "Elige los componentes de un kanji",
    "Clear": "Limpiar",
    "Clear it": "Borrarlo",
    "Clear the history": "Borrar el historial",
    "Clear the whole history?": "¿Borrar todo el historial?",
    "Clock": "Reloj",
    "common": "común",
    "Components": "Componentes",
    "Copy kd2-core-DATE.db to this folder: %s": "Copia kd2-core-FECHA.db a esta carpeta: %s",
    "Credits and licenses": "Créditos y licencias",
    "Cyan": "Cian",
    "Damaged": "Dañado",
    "Data": "Datos",
    "Dictionary": "Diccionario",
    "Display": "Pantalla",
    "English": "Inglés",
    "Example sentences": "Oraciones de ejemplo",
    "Example sentences: Tatoeba, CC BY 2.0 FR, by the author given with each: tatoeba.org":
        "Oraciones de ejemplo: Tatoeba, CC BY 2.0 FR, del autor que se indica en cada una: tatoeba.org",
    "Exit": "Salir",
    "Exit KaiJisho": "Salir de KaiJisho",
    "Exit KaiJisho?": "¿Salir de KaiJisho?",
    "explanation": "explicación",
    "Favorites": "Favoritos",
    "figuratively": "en sentido figurado",
    "Folder": "Carpeta",
    "For an older KaiJisho": "Para un KaiJisho más viejo",
    "For a newer KaiJisho": "Para un KaiJisho más nuevo",
    "History": "Historial",
    "How words are looked for, and what a word's page shows.": "Cómo se buscan las palabras y qué muestra su página.",
    "In names": "En nombres",
    "Japanese": "Japonés",
    "Japanese, romaji or a meaning": "Japonés, romaji o un significado",
    "JMdict, JMnedict, KANJIDIC2 and RADKFILE/KRADFILE are the property of the Electronic Dictionary Research and Development Group, "
    "and are used in conformance with the Group's licence (CC BY-SA 4.0): www.edrdg.org/edrdg/licence.html":
        "JMdict, JMnedict, KANJIDIC2 y RADKFILE/KRADFILE son propiedad del Electronic Dictionary Research and Development Group y se usan "
        "conforme a la licencia del grupo (CC BY-SA 4.0): www.edrdg.org/edrdg/licence.html",
    "KaiJisho's language. Meanings stay in English; example sentences use it when Tatoeba has them.":
        "El idioma de KaiJisho. Los significados quedan en inglés; las oraciones de ejemplo lo usan cuando Tatoeba las tiene.",
    "Kanji": "Kanji",
    "JLPT levels": "Niveles JLPT",
    "Estimates: there are no official lists. See About, Sources.": "Son estimados: no hay listas oficiales. Ver Acerca de, Fuentes.",
    "JLPT N%d (estimate)": "JLPT N%d (estimado)",
    "JLPT levels are estimates (there are no official lists): Jonathan Waller's JLPT Resources, CC BY: tanos.co.uk/jlpt. "
    "Words matched by yomitan-jlpt-vocab (CC BY-SA 4.0); kanji lists as kept by OpenJLPT.":
        "Los niveles JLPT son estimados (no hay listas oficiales): JLPT Resources de Jonathan Waller, CC BY: tanos.co.uk/jlpt. "
        "Palabras relacionadas por yomitan-jlpt-vocab (CC BY-SA 4.0); listas de kanji según las guarda OpenJLPT.",
    "Keeps the words you open, on the SD card.": "Guarda en la tarjeta SD las palabras que abres.",
    "Kun'yomi": "Kun'yomi",
    "Language": "Idioma",
    "Language, colors, text size and clock.": "Idioma, colores, tamaño del texto y reloj.",
    "Large": "Grande",
    "literally": "literalmente",
    "Look again": "Buscar otra vez",
    "Look for the dictionary again": "Buscar el diccionario otra vez",
    "Made by": "Hecho por",
    "Medium": "Mediano",
    "No favorites yet.": "Todavía no hay favoritos.",
    "No kanji is read so.": "Ningún kanji se lee así.",
    "No words found.": "No se encontraron palabras.",
    "No words yet.": "Todavía no hay palabras.",
    "Not affiliated with any of them, nor with Nintendo.": "Sin afiliación con ninguno de ellos ni con Nintendo.",
    "Not there": "No está",
    "number %d in newspapers": "número %d en periódicos",
    "Of the lists, the pages and the menus.": "De las listas, las páginas y los menús.",
    "Meanings in English": "Significados en inglés",
    "Off": "No",
    "On": "Sí",
    "On a word's page, with their authors.": "En la página de una palabra, con sus autores.",
    "On'yomi": "On'yomi",
    "only %s": "solo %s",
    "Open": "Abierto",
    "Open source (AGPL 3.0)  ·  by Mizuiro": "Código abierto (AGPL 3.0)  ·  por Mizuiro",
    "Opening...": "Abriendo...",
    "Opposite": "Opuesto",
    "Order: by reading": "Orden: por lectura",
    "Order: newest first": "Orden: primero lo nuevo",
    "Pink": "Rosa",
    "Purple": "Morado",
    "Read %s: %d": "Se leen %s: %d",
    "Remove all the favorites": "Quitar todos los favoritos",
    "Remove all the favorites?": "¿Quitar todos los favoritos?",
    "Remove them": "Quitarlos",
    "Removed from favorites.": "Quitada de favoritos.",
    "Romaji": "Romaji",
    "school grade %d": "grado escolar %d",
    "Search": "Buscar",
    "secondary school": "secundaria",
    "See": "Ver",
    "Settings": "Configuración",
    "Small": "Pequeño",
    "Sources": "Fuentes",
    "SQLite (public domain), Zstandard (BSD), stb_image and stb_truetype (public domain or MIT), curl, Jansson (MIT), "
    "zlib, Noto Sans (SIL OFL 1.1) and the console's fonts. Also libnx, libounce and Mesa.":
        "SQLite (dominio público), Zstandard (BSD), stb_image y stb_truetype (dominio público o MIT), curl, Jansson (MIT), "
        "zlib, Noto Sans (SIL OFL 1.1) y las fuentes de la consola. También libnx, libounce y Mesa.",
    "Strokes: KanjiVG, (c) Ulrich Apel, CC BY-SA 3.0: kanjivg.tagaini.net":
        "Trazos: KanjiVG, (c) Ulrich Apel, CC BY-SA 3.0: kanjivg.tagaini.net",
    "Text size": "Tamaño del texto",
    "That language couldn't be read.": "No se pudo leer ese idioma.",
    "The color of the chosen row and the marks.": "El color de la fila elegida y de las marcas.",
    "Every license: github.com/mizuiroame/kaijisho, docs/legal.md": "Todas las licencias: github.com/mizuiroame/kaijisho, docs/legal.md",
    "The dictionary can't be opened.": "No se puede abrir el diccionario.",
    "The dictionary couldn't be read.": "No se pudo leer el diccionario.",
    "The dictionary couldn't be started.": "No se pudo iniciar el diccionario.",
    "The dictionary isn't on the SD card yet.": "El diccionario todavía no está en la tarjeta SD.",
    "The dictionary's files are made from these sources. They aren't part of the app.":
        "Los archivos del diccionario se hacen con estas fuentes. No son parte de la app.",
    "The dictionary's files on the SD card.": "Los archivos del diccionario en la tarjeta SD.",
    "The favorites are full.": "Los favoritos están llenos.",
    "The file's date is that of the JMdict it was made from.": "La fecha es la del JMdict con que se hizo el archivo.",
    "The keyboard couldn't be opened.": "No se pudo abrir el teclado.",
    "The list couldn't be saved on the SD card.": "No se pudo guardar la lista en la tarjeta SD.",
    "The settings couldn't be saved on the SD card.": "No se pudo guardar la configuración en la tarjeta SD.",
    "The time at the top right.": "La hora de arriba a la derecha.",
    "The version, where the dictionary comes from, and licenses.": "La versión, de dónde viene el diccionario y las licencias.",
    "The words you open are kept here.": "Aquí se guardan las palabras que abres.",
    "This kanji isn't in the dictionary.": "Este kanji no está en el diccionario.",
    "This word isn't in the dictionary.": "Esta palabra no está en el diccionario.",
    "Try another spelling, or the other language.": "Prueba otra escritura o el otro idioma.",
    "used in names": "se usa en nombres",
    "Vermilion": "Bermellón",
    "What KaiJisho is made with.": "Con qué está hecho KaiJisho.",
    "What letters typed are taken as first. Japanese letters are always Japanese.":
        "Cómo se toman primero las letras latinas. Las japonesas siempre son japonés.",
    "Where the dictionary comes from.": "De dónde viene el diccionario.",
    "Where the files are looked for.": "Dónde se buscan los archivos.",
    "With these components: %d": "Con estos componentes: %d",
    "Write in Japanese, in romaji (taberu, kōhī) or in English. Conjugated words are found too.":
        "Escribe en japonés, en romaji (taberu, kōhī) o en inglés. También se encuentran las palabras conjugadas.",
    "X on a word, or holding a finger on it, keeps it here.": "X sobre una palabra, o mantener el dedo en ella, la guarda aquí.",
    "%d favorites saved for Anki in %s. On a PC: Anki, File, Import.":
        "%d favoritos guardados para Anki en %s. En una PC: Anki, Archivo, Importar.",
    "%s installed: open KaiJisho again":
        "%s instalada: abre KaiJisho de nuevo",
    "%s is out":
        "Salió la %s",
    "%s is out, in Brewstore":
        "Salió la %s, en Brewstore",
    "%s is out, with new data: A says how":
        "Salió la %s, con datos nuevos: A dice cómo",
    "%s is out: A installs it":
        "Salió la %s: A la instala",
    "%s is out: A looks again":
        "Salió la %s: A vuelve a buscar",
    "A looks for one now, or installs the one found (checked against GitHub's SHA-256).":
        "A busca una ahora, o instala la encontrada (comprobada con el SHA-256 de GitHub).",
    "Already on it.":
        "Ya está en eso.",
    "Asks GitHub once a day whether there's a newer KaiJisho, and says so. Nothing else is sent.":
        "Pregunta a GitHub una vez al día si hay un KaiJisho más nuevo, y lo dice. No se envía nada más.",
    "Close KaiJisho and open it again to use the new version.":
        "Cierra KaiJisho y ábrelo de nuevo para usar la versión nueva.",
    "Couldn't look: A tries again":
        "No se pudo buscar: A lo intenta de nuevo",
    "Downloading %s... %d%%":
        "Descargando la %s... %d%%",
    "GitHub couldn't be reached.":
        "No se pudo conectar con GitHub.",
    "GitHub's answer about the latest version couldn't be used.":
        "No se pudo usar la respuesta de GitHub sobre la última versión.",
    "KaiJisho %s is installed: it runs from the next start.":
        "KaiJisho %s está instalado: se usa desde el próximo inicio.",
    "KaiJisho %s is out, on its GitHub page.":
        "Salió KaiJisho %s, en su página de GitHub.",
    "KaiJisho %s is out, with new dictionary files: update it in Brewstore.":
        "Salió KaiJisho %s, con archivos de diccionario nuevos: actualízalo en Brewstore.",
    "KaiJisho %s is out: Settings > About installs it.":
        "Salió KaiJisho %s: Configuración > Acerca de lo instala.",
    "KaiJisho %s is out: update it in Brewstore.":
        "Salió KaiJisho %s: actualízalo en Brewstore.",
    "KaiJisho is up to date.":
        "KaiJisho está al día.",
    "Look for new versions":
        "Buscar versiones nuevas",
    "Looking...":
        "Buscando...",
    "New version":
        "Versión nueva",
    "Not installed: A tries again":
        "No se instaló: A lo intenta de nuevo",
    "Save them for Anki":
        "Guardarlos para Anki",
    "Name":
        "Nombre",
    "female given name":
        "nombre de pila femenino",
    "male given name":
        "nombre de pila masculino",
    "[A] What it is  [RS] Page  [Y] Search  [L][R] Language  [ZL][ZR] Tabs  [+] Menu":
        "[A] Qué es  [RS] Página  [Y] Buscar  [L][R] Idioma  [ZL][ZR] Pestañas  [+] Menú",
    "Proper names":
        "Nombres propios",
    "Names of people and places (JMnedict), shown after the words when you search. Optional.":
        "Nombres de personas y lugares (JMnedict), mostrados tras las palabras al buscar. Opcional.",
    "Save them as a deck (.apkg)":
        "Guardarlos como mazo (.apkg)",
    "The deck for KaiCards and Anki couldn't be written on the SD card.":
        "No se pudo escribir el mazo para KaiCards y Anki en la tarjeta SD.",
    "%d favorites saved for KaiCards and Anki in %s.":
        "%d favoritos guardados para KaiCards y Anki en %s.",
    "The download didn't match GitHub's checksum: nothing was changed.":
        "La descarga no coincidió con la suma de verificación de GitHub: no se cambió nada.",
    "The file for Anki couldn't be written on the SD card.":
        "No se pudo escribir el archivo para Anki en la tarjeta SD.",
    "The network can't be used.":
        "No se puede usar la red.",
    "The new version couldn't be downloaded.":
        "No se pudo descargar la versión nueva.",
    "The new version couldn't be written to the card: nothing was changed.":
        "No se pudo escribir la versión nueva en la tarjeta: no se cambió nada.",
    "This is %s: A looks now":
        "Esta es la %s: A busca ahora",
    "Up to date":
        "Al día",
    "Update it in Brewstore.":
        "Actualízalo en Brewstore.",
}


def main() -> None:
    pairs = {**tag_texts.spanish(), **PAIRS}
    lines = ["# KaiJisho in Spanish (Latin America). Written by tools/make_lang_es.py.",
             "language = Español (Latinoamérica)", ""]
    for english in sorted(pairs, key=lambda t: (t.lower(), t)):
        lines += [english, pairs[english], ""]
    (ROOT / "assets/lang_es.txt").write_text("\n".join(lines), encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
