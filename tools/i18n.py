"""
Traducciones de ASCII Renderer / ASCII Exporter.

El texto base del codigo esta en ingles. Este script:
  1. ejecuta lupdate para extraer los textos a translations/ascii_<lang>.ts
  2. rellena cada traduccion a partir de la tabla de abajo
Luego CMake (qt_add_translations) compila los .ts a .qm y los incrusta en el .exe.

Para agregar un idioma: agrega su codigo a LANGS y una columna en cada fila de TABLE.
Uso:  python tools/i18n.py
"""
import os
import subprocess
import sys
import xml.etree.ElementTree as ET

LANGS = ["es", "pt", "fr", "de", "it"]
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
LUPDATE = "C:/Qt/6.12.0/mingw_64/bin/lupdate.exe"

# ingles (texto del codigo) -> (es, pt, fr, de, it)
TABLE = {
    "Choose color": ("Elegir color", "Escolher cor", "Choisir une couleur", "Farbe wählen", "Scegli colore"),
    "Video error: %1": ("Error de video: %1", "Erro de vídeo: %1", "Erreur vidéo : %1", "Videofehler: %1", "Errore video: %1"),
    "Ready. Open or drop an image or a video.": (
        "Listo. Abre o arrastra una imagen o un video.", "Pronto. Abra ou arraste uma imagem ou um vídeo.",
        "Prêt. Ouvrez ou déposez une image ou une vidéo.", "Bereit. Öffne oder ziehe ein Bild oder Video hierher.",
        "Pronto. Apri o trascina un'immagine o un video."),
    "Open image or video...": ("Abrir imagen o video...", "Abrir imagem ou vídeo...", "Ouvrir une image ou une vidéo...",
                               "Bild oder Video öffnen...", "Apri immagine o video..."),
    "No file": ("Ningún archivo", "Nenhum arquivo", "Aucun fichier", "Keine Datei", "Nessun file"),
    "Photos: jpg, png, bmp, webp  ·  Videos: mp4, mpg, avi, mkv, webm, mov": (
        "Fotos: jpg, png, bmp, webp  ·  Videos: mp4, mpg, avi, mkv, webm, mov",
        "Fotos: jpg, png, bmp, webp  ·  Vídeos: mp4, mpg, avi, mkv, webm, mov",
        "Photos : jpg, png, bmp, webp  ·  Vidéos : mp4, mpg, avi, mkv, webm, mov",
        "Fotos: jpg, png, bmp, webp  ·  Videos: mp4, mpg, avi, mkv, webm, mov",
        "Foto: jpg, png, bmp, webp  ·  Video: mp4, mpg, avi, mkv, webm, mov"),
    "File": ("Archivo", "Arquivo", "Fichier", "Datei", "File"),
    "Custom": ("Personalizado", "Personalizado", "Personnalisé", "Benutzerdefiniert", "Personalizzato"),
    "Densest to lightest": ("De más denso a menos denso", "Do mais denso ao menos denso", "Du plus dense au moins dense",
                            "Von dicht nach licht", "Dal più denso al meno denso"),
    "Default": ("Por defecto", "Padrão", "Par défaut", "Standard", "Predefinito"),
    "Density (densest to lightest)": ("Densidad (de más denso a menos denso)", "Densidade (do mais denso ao menos denso)",
                                      "Densité (du plus dense au moins dense)", "Dichte (von dicht nach licht)",
                                      "Densità (dal più denso al meno denso)"),
    "Font size": ("Tamaño de fuente", "Tamanho da fonte", "Taille de police", "Schriftgröße", "Dimensione carattere"),
    "Characters": ("Caracteres", "Caracteres", "Caractères", "Zeichen", "Caratteri"),
    "Use the pixel's original color": ("Usar el color original del píxel", "Usar a cor original do pixel",
                                       "Utiliser la couleur d'origine du pixel", "Originalfarbe des Pixels verwenden",
                                       "Usa il colore originale del pixel"),
    "Click: background  ·  Right click: characters": (
        "Clic: fondo  ·  Clic derecho: caracteres", "Clique: fundo  ·  Clique direito: caracteres",
        "Clic : fond  ·  Clic droit : caractères", "Klick: Hintergrund  ·  Rechtsklick: Zeichen",
        "Clic: sfondo  ·  Clic destro: caratteri"),
    "Background": ("Fondo", "Fundo", "Fond", "Hintergrund", "Sfondo"),
    "Click a color: background  ·  Right click: characters": (
        "Clic en un color: fondo  ·  Clic derecho: caracteres", "Clique numa cor: fundo  ·  Clique direito: caracteres",
        "Clic sur une couleur : fond  ·  Clic droit : caractères", "Farbe anklicken: Hintergrund  ·  Rechtsklick: Zeichen",
        "Clic su un colore: sfondo  ·  Clic destro: caratteri"),
    "Colors": ("Colores", "Cores", "Couleurs", "Farben", "Colori"),
    "Invert (for light backgrounds)": ("Invertir (para fondos claros)", "Inverter (para fundos claros)",
                                       "Inverser (pour fonds clairs)", "Invertieren (für helle Hintergründe)",
                                       "Inverti (per sfondi chiari)"),
    "Brightness": ("Brillo", "Brilho", "Luminosité", "Helligkeit", "Luminosità"),
    "Contrast": ("Contraste", "Contraste", "Contraste", "Kontrast", "Contrasto"),
    "Adjustments": ("Ajustes", "Ajustes", "Réglages", "Anpassungen", "Regolazioni"),
    "Export": ("Exportar", "Exportar", "Exporter", "Exportieren", "Esporta"),
    "Buy ASCII Exporter": ("Comprar ASCII Exporter", "Comprar ASCII Exporter", "Acheter ASCII Exporter",
                           "ASCII Exporter kaufen", "Acquista ASCII Exporter"),
    "Export your creations to PNG, JPG, TXT and MP4 video with audio.\n%1": (
        "Exporta tus creaciones a PNG, JPG, TXT y video MP4 con audio.\n%1",
        "Exporte suas criações para PNG, JPG, TXT e vídeo MP4 com áudio.\n%1",
        "Exportez vos créations en PNG, JPG, TXT et vidéo MP4 avec le son.\n%1",
        "Exportiere deine Werke als PNG, JPG, TXT und MP4-Video mit Ton.\n%1",
        "Esporta le tue creazioni in PNG, JPG, TXT e video MP4 con audio.\n%1"),
    'Drop an image or a video here\n\nor use "Open image or video..."': (
        'Arrastra aquí una imagen o un video\n\no usa "Abrir imagen o video..."',
        'Arraste uma imagem ou um vídeo aqui\n\nou use "Abrir imagem ou vídeo..."',
        'Déposez une image ou une vidéo ici\n\nou utilisez « Ouvrir une image ou une vidéo... »',
        'Ziehe ein Bild oder Video hierher\n\noder nutze „Bild oder Video öffnen..."',
        'Trascina qui un\'immagine o un video\n\noppure usa "Apri immagine o video..."'),
    "%1 x %2 px  ·  %3 x %4 characters  ·  %5": (
        "%1 x %2 px  ·  %3 x %4 caracteres  ·  %5", "%1 x %2 px  ·  %3 x %4 caracteres  ·  %5",
        "%1 x %2 px  ·  %3 x %4 caractères  ·  %5", "%1 x %2 px  ·  %3 x %4 Zeichen  ·  %5",
        "%1 x %2 px  ·  %3 x %4 caratteri  ·  %5"),
    "Video": ("Video", "Vídeo", "Vidéo", "Video", "Video"),
    "Image": ("Imagen", "Imagem", "Image", "Bild", "Immagine"),
    "Open image or video": ("Abrir imagen o video", "Abrir imagem ou vídeo", "Ouvrir une image ou une vidéo",
                            "Bild oder Video öffnen", "Apri immagine o video"),
    "Images and videos (%1);;Images (%2);;Videos (%3)": (
        "Imágenes y videos (%1);;Imágenes (%2);;Videos (%3)", "Imagens e vídeos (%1);;Imagens (%2);;Vídeos (%3)",
        "Images et vidéos (%1);;Images (%2);;Vidéos (%3)", "Bilder und Videos (%1);;Bilder (%2);;Videos (%3)",
        "Immagini e video (%1);;Immagini (%2);;Video (%3)"),
    "Could not open": ("No se pudo abrir", "Não foi possível abrir", "Impossible d'ouvrir", "Öffnen fehlgeschlagen",
                       "Impossibile aprire"),
    "Could not read the image:\n%1": ("No se pudo leer la imagen:\n%1", "Não foi possível ler a imagem:\n%1",
                                      "Impossible de lire l'image :\n%1", "Bild konnte nicht gelesen werden:\n%1",
                                      "Impossibile leggere l'immagine:\n%1"),
    "Image  ·  %1 x %2 px": ("Imagen  ·  %1 x %2 px", "Imagem  ·  %1 x %2 px", "Image  ·  %1 x %2 px",
                             "Bild  ·  %1 x %2 px", "Immagine  ·  %1 x %2 px"),
    "Video  ·  plays in a loop": ("Video  ·  se reproduce en bucle", "Vídeo  ·  reproduz em loop",
                                  "Vidéo  ·  lecture en boucle", "Video  ·  wird in Schleife abgespielt",
                                  "Video  ·  riproduzione in loop"),
    "Unsupported format": ("Formato no soportado", "Formato não suportado", "Format non pris en charge",
                           "Nicht unterstütztes Format", "Formato non supportato"),
    "Supported formats:\nPhotos: %1\nVideos: %2": (
        "Formatos permitidos:\nFotos: %1\nVideos: %2", "Formatos suportados:\nFotos: %1\nVídeos: %2",
        "Formats pris en charge :\nPhotos : %1\nVidéos : %2", "Unterstützte Formate:\nFotos: %1\nVideos: %2",
        "Formati supportati:\nFoto: %1\nVideo: %2"),
    "First open an image or a video.": ("Primero abre una imagen o un video.", "Primeiro abra uma imagem ou um vídeo.",
                                        "Ouvrez d'abord une image ou une vidéo.", "Öffne zuerst ein Bild oder Video.",
                                        "Apri prima un'immagine o un video."),
    "Export image": ("Exportar imagen", "Exportar imagem", "Exporter l'image", "Bild exportieren", "Esporta immagine"),
    "PNG image (*.png);;JPG image (*.jpg);;ASCII text (*.txt)": (
        "Imagen PNG (*.png);;Imagen JPG (*.jpg);;Texto ASCII (*.txt)",
        "Imagem PNG (*.png);;Imagem JPG (*.jpg);;Texto ASCII (*.txt)",
        "Image PNG (*.png);;Image JPG (*.jpg);;Texte ASCII (*.txt)",
        "PNG-Bild (*.png);;JPG-Bild (*.jpg);;ASCII-Text (*.txt)",
        "Immagine PNG (*.png);;Immagine JPG (*.jpg);;Testo ASCII (*.txt)"),
    "Exported: %1": ("Exportado: %1", "Exportado: %1", "Exporté : %1", "Exportiert: %1", "Esportato: %1"),
    "Export error": ("Error al exportar", "Erro ao exportar", "Erreur d'exportation", "Exportfehler",
                     "Errore di esportazione"),
    "Export video": ("Exportar video", "Exportar vídeo", "Exporter la vidéo", "Video exportieren", "Esporta video"),
    "MP4 video (*.mp4);;Current frame PNG (*.png);;Current frame JPG (*.jpg);;Current frame as text (*.txt)": (
        "Video MP4 (*.mp4);;Cuadro actual PNG (*.png);;Cuadro actual JPG (*.jpg);;Cuadro actual en texto (*.txt)",
        "Vídeo MP4 (*.mp4);;Quadro atual PNG (*.png);;Quadro atual JPG (*.jpg);;Quadro atual em texto (*.txt)",
        "Vidéo MP4 (*.mp4);;Image actuelle PNG (*.png);;Image actuelle JPG (*.jpg);;Image actuelle en texte (*.txt)",
        "MP4-Video (*.mp4);;Aktuelles Bild PNG (*.png);;Aktuelles Bild JPG (*.jpg);;Aktuelles Bild als Text (*.txt)",
        "Video MP4 (*.mp4);;Fotogramma attuale PNG (*.png);;Fotogramma attuale JPG (*.jpg);;Fotogramma attuale come testo (*.txt)"),
    "Frame exported: %1": ("Cuadro exportado: %1", "Quadro exportado: %1", "Image exportée : %1",
                           "Bild exportiert: %1", "Fotogramma esportato: %1"),
    "Choose a name different from the original video.": (
        "Elige un nombre distinto al video original.", "Escolha um nome diferente do vídeo original.",
        "Choisissez un nom différent de la vidéo d'origine.", "Wähle einen anderen Namen als das Originalvideo.",
        "Scegli un nome diverso dal video originale."),
    "Preparing export...": ("Preparando exportación...", "Preparando exportação...", "Préparation de l'exportation...",
                            "Export wird vorbereitet...", "Preparazione esportazione..."),
    "Cancel": ("Cancelar", "Cancelar", "Annuler", "Abbrechen", "Annulla"),
    "Exporting video": ("Exportando video", "Exportando vídeo", "Exportation de la vidéo", "Video wird exportiert",
                        "Esportazione video"),
    "Cancelling...": ("Cancelando...", "Cancelando...", "Annulation...", "Wird abgebrochen...", "Annullamento..."),
    "Export complete": ("Exportación completa", "Exportação concluída", "Exportation terminée", "Export abgeschlossen",
                        "Esportazione completata"),
    "ffprobe could not read the video:\n%1": ("ffprobe no pudo leer el video:\n%1", "O ffprobe não conseguiu ler o vídeo:\n%1",
                                              "ffprobe n'a pas pu lire la vidéo :\n%1", "ffprobe konnte das Video nicht lesen:\n%1",
                                              "ffprobe non è riuscito a leggere il video:\n%1"),
    "The file has no video track.": ("El archivo no contiene una pista de video.", "O arquivo não contém uma faixa de vídeo.",
                                     "Le fichier ne contient pas de piste vidéo.", "Die Datei enthält keine Videospur.",
                                     "Il file non contiene una traccia video."),
    "Could not determine the video resolution.": (
        "No se pudo determinar la resolución del video.", "Não foi possível determinar a resolução do vídeo.",
        "Impossible de déterminer la résolution de la vidéo.", "Die Videoauflösung konnte nicht ermittelt werden.",
        "Impossibile determinare la risoluzione del video."),
    "Could not save the image to:\n%1": ("No se pudo guardar la imagen en:\n%1", "Não foi possível salvar a imagem em:\n%1",
                                         "Impossible d'enregistrer l'image dans :\n%1", "Bild konnte nicht gespeichert werden:\n%1",
                                         "Impossibile salvare l'immagine in:\n%1"),
    "ffmpeg / ffprobe not found.\nPlace them next to ASCII Exporter or add them to the PATH.": (
        "No se encontró ffmpeg / ffprobe.\nColócalos junto a ASCII Exporter o agrégalos al PATH.",
        "ffmpeg / ffprobe não encontrados.\nColoque-os junto ao ASCII Exporter ou adicione-os ao PATH.",
        "ffmpeg / ffprobe introuvables.\nPlacez-les à côté d'ASCII Exporter ou ajoutez-les au PATH.",
        "ffmpeg / ffprobe nicht gefunden.\nLege sie neben ASCII Exporter oder füge sie dem PATH hinzu.",
        "ffmpeg / ffprobe non trovati.\nMettili accanto ad ASCII Exporter o aggiungili al PATH."),
    "Analyzing video...": ("Analizando video...", "Analisando vídeo...", "Analyse de la vidéo...", "Video wird analysiert...",
                           "Analisi del video..."),
    "Could not start ffmpeg.": ("No se pudo iniciar ffmpeg.", "Não foi possível iniciar o ffmpeg.",
                                "Impossible de démarrer ffmpeg.", "ffmpeg konnte nicht gestartet werden.",
                                "Impossibile avviare ffmpeg."),
    "Frame %1 of %2  -  %3 fps  -  ~%4 s left": (
        "Cuadro %1 de %2  -  %3 fps  -  faltan ~%4 s", "Quadro %1 de %2  -  %3 fps  -  faltam ~%4 s",
        "Image %1 sur %2  -  %3 ips  -  ~%4 s restantes", "Bild %1 von %2  -  %3 fps  -  noch ~%4 s",
        "Fotogramma %1 di %2  -  %3 fps  -  ~%4 s rimanenti"),
    "Frame %1  -  %2 fps": ("Cuadro %1  -  %2 fps", "Quadro %1  -  %2 fps", "Image %1  -  %2 ips", "Bild %1  -  %2 fps",
                            "Fotogramma %1  -  %2 fps"),
    "Export cancelled.": ("Exportación cancelada.", "Exportação cancelada.", "Exportation annulée.", "Export abgebrochen.",
                          "Esportazione annullata."),
    "Finishing file...": ("Finalizando archivo...", "Finalizando arquivo...", "Finalisation du fichier...",
                          "Datei wird abgeschlossen...", "Finalizzazione del file..."),
    "Error encoding the video:\n%1": ("Error al codificar el video:\n%1", "Erro ao codificar o vídeo:\n%1",
                                      "Erreur lors de l'encodage de la vidéo :\n%1", "Fehler beim Kodieren des Videos:\n%1",
                                      "Errore durante la codifica del video:\n%1"),
    "Done": ("Listo", "Concluído", "Terminé", "Fertig", "Fatto"),
    "Video exported (%1 frames):\n%2": ("Video exportado (%1 cuadros):\n%2", "Vídeo exportado (%1 quadros):\n%2",
                                        "Vidéo exportée (%1 images) :\n%2", "Video exportiert (%1 Bilder):\n%2",
                                        "Video esportato (%1 fotogrammi):\n%2"),
    # Nombres de las densidades predefinidas
    "Classic": ("Clásico", "Clássico", "Classique", "Klassisch", "Classico"),
    "Simple": ("Simple", "Simples", "Simple", "Einfach", "Semplice"),
    "Detailed": ("Detallado", "Detalhado", "Détaillé", "Detailliert", "Dettagliato"),
    "Blocks": ("Bloques", "Blocos", "Blocs", "Blöcke", "Blocchi"),
    "Numbers": ("Números", "Números", "Chiffres", "Zahlen", "Numeri"),
    "Binary": ("Binario", "Binário", "Binaire", "Binär", "Binario"),
    "Dots": ("Puntos", "Pontos", "Points", "Punkte", "Punti"),
    "3D mask model: \"V for Vendetta - Anonymous Mask\" by pixelAlp (CC BY 4.0)": (
        "Modelo 3D de la máscara: \"V for Vendetta - Anonymous Mask\" por pixelAlp (CC BY 4.0)",
        "Modelo 3D da máscara: \"V for Vendetta - Anonymous Mask\" por pixelAlp (CC BY 4.0)",
        "Modèle 3D du masque : « V for Vendetta - Anonymous Mask » par pixelAlp (CC BY 4.0)",
        "3D-Maskenmodell: „V for Vendetta - Anonymous Mask\" von pixelAlp (CC BY 4.0)",
        "Modello 3D della maschera: \"V for Vendetta - Anonymous Mask\" di pixelAlp (CC BY 4.0)"),
}


def main():
    os.makedirs(os.path.join(ROOT, "translations"), exist_ok=True)
    missing = set()
    for idx, lang in enumerate(LANGS):
        ts = os.path.join(ROOT, "translations", f"ascii_{lang}.ts")
        subprocess.run([LUPDATE, "-silent", "-no-obsolete", "-locations", "none", "-source-language", "en",
                        "-target-language", lang, os.path.join(ROOT, "src"), "-ts", ts], check=True)
        tree = ET.parse(ts)
        for msg in tree.getroot().iter("message"):
            src = msg.find("source").text
            tr = msg.find("translation")
            if src in TABLE:
                tr.text = TABLE[src][idx]
                tr.attrib.pop("type", None)        # quita "unfinished"
            else:
                missing.add(src)
        tree.write(ts, encoding="utf-8", xml_declaration=True)
    if missing:
        print("Sin traduccion:", *sorted(missing), sep="\n  ")
        sys.exit(1)
    print("Traducciones actualizadas:", ", ".join(LANGS))


if __name__ == "__main__":
    main()
