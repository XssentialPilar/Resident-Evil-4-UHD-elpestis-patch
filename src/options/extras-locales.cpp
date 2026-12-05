#include "extras.h"
#include "language-options.h"

namespace {
constexpr ExtraLabels english{
    "EXTRAS", "Configure the optional enhancements.", "ON", "OFF",
    "The setting could not be saved.", "Select a setting to toggle it.",
    {"ITEM PICKUP TRANSPARENCY", "REMOVE ORANGE TINT", "SHARPER IMAGE",
     "REMOVE FILM GRAIN", "IMPROVE WATER", "QUICK EXIT", "REMOVE EXTRA STICK DEAD ZONE", "SKIP STARTUP LOGOS",
         u8"GAMECUBE KNIFE SOUND", u8"QUIET ASHLEY ARMOR"},
    {"Show the background when examining a newly picked-up item.",
     "Remove the orange tint caused by the broken glow effect.",
     "Use the sharper image buffer.",
     "Remove the film-grain effect.",
     "Restore the strength of the water effect.",
     "Shorten the fade when quitting the game.",
     "Remove the second right-stick dead zone for XInput controllers.",
     "Skip the publisher logos the next time you start the game.",
         u8"Uses the GameCube knife sound.", u8"Silences the clanking of Ashley’s armor."}
};

constexpr ExtraLabels locales[]{
    {
        u8"追加設定", u8"追加機能の設定を変更します。", u8"オン", u8"オフ",
        u8"設定を保存できませんでした。", u8"項目を選ぶとオンとオフを切り替えられます。",
        {u8"アイテム取得画面の透過", u8"オレンジ色のかぶりを除去", u8"画像を鮮明にする",
         u8"フィルム粒子を除去", u8"水の描写を改善", u8"終了を短縮", u8"右スティックの追加デッドゾーンを解除",
         u8"起動時のロゴをスキップ",
         u8"ゲームキューブ版のナイフ音", u8"アシュリーの鎧の音を消す"},
        {u8"拾ったアイテムを確認するときに背景を表示します。",
         u8"発光効果による画面全体のオレンジ色を取り除きます。",
         u8"画像のぼやけを抑えます。", u8"フィルムの粒子効果を取り除きます。",
         u8"水の描写効果の強さを戻します。", u8"ゲーム終了時のフェードを短縮します。",
         u8"XInputの右スティックに重ねて適用されるデッドゾーンを解除します。",
         u8"次回の起動時にメーカーのロゴをスキップします。",
         u8"ゲームキューブ版のナイフ音を使います。", u8"アシュリーの鎧が立てる音を消します。"}
    },
    english,
    english,
    {
        "EXTRAS", u8"Optionale Verbesserungen konfigurieren.", "EIN", "AUS",
        "Die Einstellung konnte nicht gespeichert werden.", u8"Zum Umschalten einen Eintrag auswählen.",
        {u8"DURCHSICHT BEI GEGENSTANDSAUFNAHME", "ORANGESTICH ENTFERNEN", u8"SCHÄRFERES BILD",
         u8"FILMKÖRNUNG ENTFERNEN", "WASSEREFFEKT VERBESSERN", "SCHNELLES BEENDEN",
         u8"ZUSÄTZLICHE STICK-TOTZONE ENTFERNEN", "STARTLOGOS ÜBERSPRINGEN",
         u8"GAMECUBE-MESSERKLANG", u8"ASHLEYS RÜSTUNG LEISE"},
        {"Zeigt den Hintergrund beim Betrachten eines aufgenommenen Gegenstands.",
         "Entfernt den Orangestich des fehlerhaften Leuchteffekts.",
         u8"Verwendet den Bildpuffer für eine schärfere Darstellung.", u8"Entfernt die Filmkörnung.",
         u8"Stellt die Stärke des Wassereffekts wieder her.", u8"Verkürzt die Ausblendung beim Beenden.",
         "Entfernt die zweite Totzone des rechten Sticks bei XInput-Controllern.",
         "Überspringt beim nächsten Spielstart die Herstellerlogos.",
         u8"Verwendet den Messerklang der GameCube-Version.", u8"Schaltet das Klappern von Ashleys Rüstung stumm."}
    },
    {
        "EXTRAS", "Configurer les options facultatives.", "OUI", "NON",
        u8"Impossible d’enregistrer le réglage.", u8"Sélectionnez une option pour l’activer ou la désactiver.",
        {u8"TRANSPARENCE À LA COLLECTE", u8"SUPPRIMER LA TEINTE ORANGE", u8"IMAGE PLUS NETTE",
         "SUPPRIMER LE GRAIN", u8"AMÉLIORER L’EAU", "SORTIE RAPIDE", u8"RETIRER LA ZONE MORTE SUPPLÉMENTAIRE",
         u8"PASSER LES LOGOS DE DÉMARRAGE",
         u8"SON DU COUTEAU GAMECUBE", u8"ARMURE D’ASHLEY SILENCIEUSE"},
        {u8"Affiche le fond lors de l’examen d’un objet ramassé.",
         u8"Retire la teinte orange produite par l’effet de lueur défectueux.",
         u8"Utilise le tampon d’image qui offre un rendu plus net.", u8"Supprime le grain de l’image.",
         u8"Rétablit l’intensité de l’effet de l’eau.", "Raccourcit le fondu en quittant le jeu.",
         u8"Retire la seconde zone morte du stick droit des manettes XInput.",
         u8"Passe les logos des éditeurs au prochain lancement du jeu.",
         u8"Utilise le son du couteau de la version GameCube.", u8"Coupe le cliquetis de l’armure d’Ashley."}
    },
    {
        "EXTRAS", "Configura las mejoras opcionales.", u8"SÍ", "NO",
        "No se pudo guardar el ajuste.", u8"Selecciona una opción para activarla o desactivarla.",
        {"TRANSPARENCIA AL RECOGER", "QUITAR TINTE NARANJA", "IMAGEN MÁS NÍTIDA",
         "QUITAR GRANO", "MEJORAR EL AGUA", "SALIDA RÁPIDA", "QUITAR ZONA MUERTA ADICIONAL",
         "OMITIR LOGOTIPOS DE INICIO",
         u8"SONIDO DE CUCHILLO DE GAMECUBE", u8"SILENCIAR ARMADURA DE ASHLEY"},
        {"Muestra el fondo al examinar un objeto recién recogido.",
         "Elimina el tinte naranja que provoca el efecto de resplandor defectuoso.",
         "Usa el búfer que produce una imagen más nítida.", "Elimina el efecto de grano de película.",
         "Recupera la intensidad del efecto del agua.", "Acorta el fundido al salir del juego.",
         "Elimina la segunda zona muerta de la palanca derecha en mandos XInput.",
         "Omite los logotipos de los editores al volver a iniciar el juego.",
         u8"Usa el sonido del cuchillo de la versión de GameCube.", u8"Silencia el ruido metálico de la armadura de Ashley."}
    },
    {
        u8"額外設定", u8"調整選用的遊戲功能。", u8"開", u8"關",
        u8"無法儲存設定。", u8"選擇項目即可開啟或關閉。",
        {u8"拾取道具時顯示背景", u8"移除橘色色偏", u8"提高畫面清晰度",
         u8"移除膠片顆粒", u8"改善水面效果", u8"快速離開", u8"移除右搖桿額外死區", u8"略過開場標誌",
         u8"GAMECUBE 版小刀音效", u8"消除艾許莉盔甲聲"},
        {u8"檢視剛拾取的道具時顯示背景。", u8"移除異常發光效果造成的橘色色偏。",
         u8"使用較清晰的畫面緩衝區。", u8"移除膠片顆粒效果。", u8"恢復水面效果的強度。",
         u8"縮短離開遊戲時的淡出時間。", u8"移除 XInput 控制器右搖桿的第二層死區。",
         u8"下次啟動遊戲時略過發行商標誌。",
         u8"使用 GameCube 版的小刀音效。", u8"消除艾許莉盔甲的碰撞聲。"}
    },
    {
        u8"额外设置", u8"调整可选的游戏功能。", u8"开", u8"关",
        u8"无法保存设置。", u8"选择项目即可开启或关闭。",
        {u8"拾取道具时显示背景", u8"移除橙色色偏", u8"提高画面清晰度",
         u8"移除胶片颗粒", u8"改善水面效果", u8"快速退出", u8"移除右摇杆额外死区", u8"跳过开场标志",
         u8"GAMECUBE 版小刀音效", u8"消除阿什莉盔甲声"},
        {u8"查看刚拾取的道具时显示背景。", u8"移除异常发光效果造成的橙色色偏。",
         u8"使用更清晰的画面缓冲区。", u8"移除胶片颗粒效果。", u8"恢复水面效果的强度。",
         u8"缩短退出游戏时的淡出时间。", u8"移除 XInput 手柄右摇杆的第二层死区。",
         u8"下次启动游戏时跳过发行商标志。",
         u8"使用 GameCube 版的小刀音效。", u8"消除阿什莉盔甲的碰撞声。"}
    },
    {
        "EXTRA", "Configura le migliorie facoltative.", u8"SÌ", "NO",
        "Impossibile salvare l’impostazione.", "Seleziona una voce per attivarla o disattivarla.",
        {"TRASPARENZA ALLA RACCOLTA", "RIMUOVI LA DOMINANTE ARANCIONE", "IMMAGINE PIÙ NITIDA",
         "RIMUOVI LA GRANA", "MIGLIORA L’ACQUA", "USCITA RAPIDA", "RIMUOVI LA ZONA MORTA AGGIUNTIVA",
         "SALTA I LOGHI ALL’AVVIO",
         u8"SUONO DEL COLTELLO GAMECUBE", u8"ARMATURA DI ASHLEY SILENZIOSA"},
        {"Mostra lo sfondo mentre esamini un oggetto appena raccolto.",
         "Elimina la dominante arancione causata dall’effetto di bagliore difettoso.",
         "Usa il buffer che produce un’immagine più nitida.", "Rimuove l’effetto di grana della pellicola.",
         "Ripristina l’intensità dell’effetto dell’acqua.", "Riduce la durata della dissolvenza all’uscita.",
         "Rimuove la seconda zona morta della levetta destra dei controller XInput.",
         "Salta i loghi degli editori al prossimo avvio del gioco.",
         u8"Usa il suono del coltello della versione GameCube.", u8"Silenzia il rumore metallico dell’armatura di Ashley."}
    },
};

constexpr SoundLabels englishSound{
    "SOUND", "Adjust the game's volume levels.",
    {"MASTER VOLUME", "MUSIC", "SOUND EFFECTS", "CUTSCENES"},
    {"Adjusts the overall volume.", "Adjusts background music.",
     "Adjusts effects, ambient sounds and gameplay voices.",
     "Adjusts cutscene audio and the merchant's dialogue."},
    "DYNAMIC VOLUME", "Automatically balances audio during exploration, action and dialogue."
};

constexpr SoundLabels soundLocales[]{
    {"サウンド", "ゲームの音量を調整します。",
     {"全体音量", "音楽", "効果音", "ムービー"},
     {"ゲーム全体の音量を調整します。", "背景音楽の音量を調整します。",
      "効果音、環境音、プレイ中の声の音量を調整します。", "ムービーと武器商人の会話の音量を調整します。"},
     "ダイナミック音量", "探索、戦闘、会話に合わせて音量のバランスを自動調整します。"},
    englishSound,
    englishSound,
    {"TON", "Die Lautstärke des Spiels einstellen.",
     {"GESAMTLAUTSTÄRKE", "MUSIK", "SOUNDEFFEKTE", "ZWISCHENSEQUENZEN"},
     {"Regelt die Gesamtlautstärke.", "Regelt die Hintergrundmusik.",
      "Regelt Effekte, Umgebungsgeräusche und Stimmen im Spiel.",
      "Regelt den Ton der Zwischensequenzen und die Stimme des Händlers."},
     "DYNAMISCHE LAUTSTÄRKE", "Passt die Lautstärke bei Erkundung, Action und Dialogen automatisch an."},
    {"SON", "Réglez les volumes du jeu.",
     {"VOLUME GÉNÉRAL", "MUSIQUE", "EFFETS SONORES", "CINÉMATIQUES"},
     {"Règle le volume général.", "Règle le volume de la musique de fond.",
      "Règle les effets, les sons ambiants et les voix en jeu.",
      "Règle le son des cinématiques et les dialogues du marchand."},
     "VOLUME DYNAMIQUE", "Équilibre automatiquement le son pendant l’exploration, l’action et les dialogues."},
    {"SONIDO", "Ajusta los niveles de volumen del juego.",
     {"VOLUMEN GENERAL", "MÚSICA", "EFECTOS DE SONIDO", "CINEMÁTICAS"},
     {"Ajusta el volumen general.", "Ajusta el volumen de la música de fondo.",
      "Ajusta los efectos, el ambiente y las voces durante la partida.",
      "Ajusta el audio de las cinemáticas y los diálogos del buhonero."},
     "VOLUMEN DINÁMICO", "Equilibra automáticamente el audio al explorar, combatir o escuchar diálogos."},
    {"聲音", "調整遊戲音量。",
     {"主音量", "音樂", "音效", "過場動畫"},
     {"調整整體音量。", "調整背景音樂的音量。",
      "調整音效、環境聲和遊玩時的人物語音。", "調整過場動畫和商人對話的音量。"},
     "動態音量", "依據探索、戰鬥或對話自動平衡音量。"},
    {"声音", "调整游戏音量。",
     {"主音量", "音乐", "音效", "过场动画"},
     {"调整整体音量。", "调整背景音乐的音量。",
      "调整音效、环境声和游玩时的人物语音。", "调整过场动画和商人对话的音量。"},
     "动态音量", "根据探索、战斗或对话自动平衡音量。"},
    {"AUDIO", "Regola i volumi del gioco.",
     {"VOLUME GENERALE", "MUSICA", "EFFETTI SONORI", "FILMATI"},
     {"Regola il volume generale.", "Regola la musica di sottofondo.",
      "Regola effetti, suoni ambientali e voci durante il gioco.",
      "Regola l’audio dei filmati e i dialoghi del mercante."},
     "VOLUME DINAMICO", "Bilancia automaticamente l’audio durante esplorazione, azione e dialoghi."},
};
}

const ExtraLabels& extraLabels(unsigned language)
{
    return language < std::size(locales) ? locales[language] : english;
}

const SoundLabels& soundLabels(unsigned language)
{
    return language < std::size(soundLocales) ? soundLocales[language] : englishSound;
}

namespace {
constexpr NativeOptionLabels englishOptions{
    "DISPLAY MODE", {"FULL SCREEN", "BORDERLESS", "WINDOWED"}, "VSYNC",
    {"Choose how the game is displayed.", "Synchronize frames with the display."},
    {"CONTROLLER SENSITIVITY", "TOGGLE SPRINT", "RELOAD WITHOUT AIMING", "FLIP ITEMS WITH KEYBOARD"},
    {"Adjusts aiming speed with a controller.", "Press the run button to start or stop running.",
     "Use Reload on the keyboard, or B or X on the controller depending on the layout.",
     "While moving an item, use Ins/PgUp or Home/End to flip it."}
};
constexpr NativeOptionLabels nativeLocales[]{
    {"画面モード", {"フルスクリーン", "ボーダーレス", "ウィンドウ"}, "垂直同期",
     {"画面の表示方法を選択します。", "画面のリフレッシュにフレームを同期します。"},
     {"コントローラー感度", "ダッシュ切り替え", "構えずにリロード", "キーでアイテムを反転"},
     {"コントローラーの照準速度を調整します。", "ダッシュボタンを押して走るか歩くかを切り替えます。",
      "キーボードのリロードキー、または操作タイプに応じてBかXを使います。",
      "アイテムの移動中にIns/PgUpかHome/Endで反転します。"}},
    englishOptions, englishOptions,
    {"ANZEIGEMODUS", {"VOLLBILD", "RAHMENLOS", "FENSTER"}, "VSYNC",
     {"Wählt den Anzeigemodus des Spiels.", "Synchronisiert Bilder mit dem Bildschirm."},
     {"CONTROLLER-EMPFINDLICHKEIT", "SPRINT UMSCHALTEN", "NACHLADEN OHNE ZIELEN", "OBJEKTE PER TASTATUR WENDEN"},
     {"Ändert das Zieltempo mit dem Controller.", "Ein Tastendruck schaltet zwischen Laufen und Gehen um.",
      "Nutze die Nachladetaste oder je nach Controller-Belegung B oder X.",
      "Beim Verschieben mit Einfg/Bild auf oder Pos1/Ende wenden."}},
    {"MODE D’AFFICHAGE", {"PLEIN ÉCRAN", "SANS BORDURE", "FENÊTRÉ"}, "SYNC. VERTICALE",
     {"Choisit le mode d’affichage du jeu.", "Synchronise les images avec l’écran."},
     {"SENSIBILITÉ DE LA MANETTE", "COURSE PAR PRESSION", "RECHARGER SANS VISER", "RETOURNER AU CLAVIER"},
     {"Règle la vitesse de visée à la manette.", "Appuyez pour démarrer ou arrêter la course.",
      "Utilisez la touche de recharge ou B ou X selon la configuration de la manette.",
      "Pendant le déplacement, retournez l’objet avec Inser/Page préc. ou Début/Fin."}},
    {"MODO DE PANTALLA", {"COMPLETA", "SIN BORDES", "VENTANA"}, "VSYNC",
     {"Elige cómo se muestra el juego.", "Sincroniza los fotogramas con el monitor."},
     {"SENSIBILIDAD DEL MANDO", "SPRINT CON PULSACIÓN", "RECARGAR SIN APUNTAR", "VOLTEAR OBJETOS CON TECLADO"},
     {"Ajusta la velocidad de apuntado con mando.", "Pulsa el botón de correr para empezar o dejar de correr.",
      "Usa la tecla de recarga o B o X en el mando, según la configuración.",
      "Mientras mueves un objeto, voltéalo con Ins/Re Pág o Inicio/Fin."}},
    {"顯示模式", {"全螢幕", "無邊框", "視窗"}, "垂直同步",
     {"選擇遊戲的顯示方式。", "將畫面更新與顯示器同步。"},
     {"控制器靈敏度", "切換奔跑", "不瞄準時換彈", "用鍵盤翻轉道具"},
     {"調整使用控制器時的瞄準速度。", "按下奔跑鍵可開始或停止奔跑。",
      "使用鍵盤的換彈鍵，或依配置按控制器的 B 鍵或 X 鍵。",
      "移動道具時，用 Ins/PgUp 或 Home/End 翻轉。"}},
    {"显示模式", {"全屏", "无边框", "窗口"}, "垂直同步",
     {"选择游戏的显示方式。", "将画面更新与显示器同步。"},
     {"手柄灵敏度", "切换奔跑", "不瞄准时换弹", "用键盘翻转道具"},
     {"调整使用手柄时的瞄准速度。", "按下奔跑键可开始或停止奔跑。",
      "使用键盘的换弹键，或按配置使用手柄的 B 键或 X 键。",
      "移动道具时，用 Ins/PgUp 或 Home/End 翻转。"}},
    {"MODALITÀ SCHERMO", {"SCHERMO INTERO", "SENZA BORDI", "FINESTRA"}, "SINCR. VERTICALE",
     {"Sceglie come visualizzare il gioco.", "Sincronizza i fotogrammi con lo schermo."},
     {"SENSIBILITÀ DEL CONTROLLER", "CORSA A PRESSIONE", "RICARICA SENZA MIRARE", "CAPOVOLGI CON TASTIERA"},
     {"Regola la velocità di mira con il controller.", "Premi il pulsante per iniziare o smettere di correre.",
      "Usa il tasto di ricarica oppure B o X in base alla configurazione del controller.",
      "Mentre sposti un oggetto, usa Ins/Pag su o Home/Fine per capovolgerlo."}},
};
}

const NativeOptionLabels& nativeOptionLabels(unsigned language)
{
    return language < std::size(nativeLocales) ? nativeLocales[language] : englishOptions;
}

namespace {
constexpr LanguageLabels englishLanguage{
    "LANGUAGES", "Choose the game language and subtitle settings.", "LANGUAGE",
    "Choose a language, then confirm to apply it.",
    "Confirm to apply the language and reload the title screen.",
    "SUBTITLES", "Show subtitles in scenes that have them.",
    "The language resources could not be loaded.",
    {"ENGLISH", "GERMAN", "FRENCH", "SPANISH", "ITALIAN", "JAPANESE", "TRADITIONAL CHINESE", "SIMPLIFIED CHINESE"},
};
constexpr LanguageLabels languageLocales[]{
    {"言語設定", "ゲームの言語と字幕を設定します。", "言語", "言語を選び、決定すると反映されます。",
     "決定すると選んだ言語でタイトル画面を表示します。", "字幕", "字幕のあるシーンで字幕を表示します。",
     "言語データを読み込めませんでした。",
     {"英語", "ドイツ語", "フランス語", "スペイン語", "イタリア語", "日本語", "中国語（繁体字）", "中国語（簡体字）"}},
    englishLanguage, englishLanguage,
    {"SPRACHEN", "Stelle die Spielsprache und die Untertitel ein.", "SPRACHE",
     "Wähle eine Sprache und bestätige die Auswahl.",
     "Bestätige, um den Titelbildschirm in der gewählten Sprache zu laden.", "UNTERTITEL",
     "Zeigt Untertitel in Szenen an, für die sie verfügbar sind.",
     "Die Sprachdateien konnten nicht geladen werden.",
     {"ENGLISCH", "DEUTSCH", "FRANZÖSISCH", "SPANISCH", "ITALIENISCH", "JAPANISCH",
      "CHINESISCH (TRADITIONELL)", "CHINESISCH (VEREINFACHT)"}},
    {"LANGUES", "Choisissez la langue du jeu et les paramètres de sous-titres.", "LANGUE",
     "Choisissez une langue, puis validez votre choix.",
     "Validez pour recharger l’écran titre dans la langue choisie.", "SOUS-TITRES",
     "Affiche les sous-titres dans les scènes qui en disposent.",
     "Impossible de charger les fichiers de langue.",
     {"ANGLAIS", "ALLEMAND", "FRANÇAIS", "ESPAGNOL", "ITALIEN", "JAPONAIS", "CHINOIS TRADITIONNEL", "CHINOIS SIMPLIFIÉ"}},
    {"IDIOMAS", "Elige el idioma del juego y configura los subtítulos.", "IDIOMA",
     "Elige un idioma y confirma para aplicarlo.",
     "Confirma para aplicar el idioma y recargar la pantalla de título.", "SUBTÍTULOS",
     "Muestra subtítulos en las escenas que disponen de ellos.",
     "No se pudieron cargar los archivos del idioma.",
     {"INGLÉS", "ALEMÁN", "FRANCÉS", "ESPAÑOL", "ITALIANO", "JAPONÉS", "CHINO TRADICIONAL", "CHINO SIMPLIFICADO"}},
    {"語言設定", "設定遊戲語言與字幕。", "語言", "選擇語言後按確認套用。", "確認後會以所選語言重新載入標題畫面。",
     "字幕", "在提供字幕的場景顯示字幕。", "無法載入語言檔案。",
     {"英語", "德語", "法語", "西班牙語", "義大利語", "日語", "繁體中文", "簡體中文"}},
    {"语言设置", "设置游戏语言与字幕。", "语言", "选择语言后按确认应用。", "确认后会以所选语言重新加载标题画面。",
     "字幕", "在提供字幕的场景显示字幕。", "无法加载语言文件。",
     {"英语", "德语", "法语", "西班牙语", "意大利语", "日语", "繁体中文", "简体中文"}},
    {"LINGUE", "Scegli la lingua del gioco e imposta i sottotitoli.", "LINGUA",
     "Scegli una lingua, poi conferma per applicarla.",
     "Conferma per applicare la lingua e ricaricare la schermata del titolo.", "SOTTOTITOLI",
     "Mostra i sottotitoli nelle scene in cui sono disponibili.",
     "Impossibile caricare i file della lingua.",
     {"INGLESE", "TEDESCO", "FRANCESE", "SPAGNOLO", "ITALIANO", "GIAPPONESE",
      "CINESE TRADIZIONALE", "CINESE SEMPLIFICATO"}},
};
}

const LanguageLabels& languageLabels(unsigned id)
{
    return id < std::size(languageLocales) ? languageLocales[id] : englishLanguage;
}
