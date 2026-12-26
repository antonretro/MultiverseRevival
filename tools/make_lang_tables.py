"""Builds / updates the UI string tables in data/ours/lang/<code>.json (engine/ui/Lang.h).

Keys are the English text itself. The tables below are merged into the existing files (existing entries for other keys
are kept), so translators can also edit the JSON files directly.

Run:  python -I tools/make_lang_tables.py
"""
import json
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LANG_DIR = os.path.join(ROOT, 'data', 'ours', 'lang')

NAMES = {
    'es': 'Español', 'fr': 'Français', 'de': 'Deutsch', 'it': 'Italiano', 'pt': 'Português', 'nl': 'Nederlands',
    'ja': '日本語', 'zh-Hans': '简体中文', 'zh-Hant': '繁體中文', 'ko': '한국어', 'ar': 'العربية',
}

# Editor labels (game/editor): the new languages. es / fr / de / it / pt / nl already have them.
NEW = ['ja', 'zh-Hans', 'zh-Hant', 'ko', 'ar']
EDITOR = {
    'About': ('このゲームについて', '关于', '關於', '정보', 'حول'),
    'Boundary': ('境界', '边界', '邊界', '경계', 'الحدود'),
    'Classic (pixel) layout': ('クラシック配置（ドット）', '经典布局（像素）', '經典配置（像素）', '클래식 배치 (도트)', 'تخطيط كلاسيكي (بكسل)'),
    'Classic layout': ('クラシック配置', '经典布局', '經典配置', '클래식 배치', 'تخطيط كلاسيكي'),
    'Copy': ('コピー', '复制', '複製', '복사', 'نسخ'),
    'Copy level code': ('コースコードをコピー', '复制关卡代码', '複製關卡代碼', '코스 코드 복사', 'نسخ رمز المرحلة'),
    'Custom blocks': ('カスタムブロック', '自定义砖块', '自訂磚塊', '커스텀 블록', 'كتل مخصصة'),
    'Cut': ('切り取り', '剪切', '剪下', '잘라내기', 'قص'),
    'Delete': ('削除', '删除', '刪除', '삭제', 'حذف'),
    'Draw': ('描く', '绘制', '繪製', '그리기', 'رسم'),
    'Duplicate': ('複製', '复制一份', '再製一份', '복제', 'تكرار'),
    'Edit text': ('テキスト編集', '编辑文字', '編輯文字', '텍스트 편집', 'تحرير النص'),
    'Enemy templates': ('敵テンプレート', '敌人模板', '敵人範本', '적 템플릿', 'قوالب الأعداء'),
    'Enter level code (clipboard)': ('コースコードを入力（クリップボード）', '输入关卡代码（剪贴板）', '輸入關卡代碼（剪貼簿）', '코스 코드 입력 (클립보드)', 'إدخال رمز المرحلة (الحافظة)'),
    'Eraser': ('消しゴム', '橡皮擦', '橡皮擦', '지우개', 'ممحاة'),
    'Exit': ('終了', '退出', '離開', '나가기', 'خروج'),
    'Exit editor': ('エディターを終了', '退出编辑器', '離開編輯器', '에디터 나가기', 'الخروج من المحرر'),
    'Export level...': ('コースを書き出す...', '导出关卡...', '匯出關卡...', '코스 내보내기...', 'تصدير المرحلة...'),
    'Export...': ('書き出す...', '导出...', '匯出...', '내보내기...', 'تصدير...'),
    'Eyedropper': ('スポイト', '吸管', '滴管', '스포이트', 'القطارة'),
    'Fill': ('塗りつぶし', '填充', '填滿', '채우기', 'تعبئة'),
    'Find object...': ('オブジェクトを探す...', '查找物件...', '尋找物件...', '오브젝트 찾기...', 'البحث عن عنصر...'),
    'From StartPoint': ('スタート地点から', '从起点', '從起點', '시작 지점부터', 'من نقطة البداية'),
    'From cursor': ('カーソル位置から', '从光标处', '從游標處', '커서 위치부터', 'من المؤشر'),
    'From start': ('最初から', '从头开始', '從頭開始', '처음부터', 'من البداية'),
    'Game themes': ('ゲームテーマ', '游戏主题', '遊戲主題', '게임 테마', 'سمات اللعبة'),
    'Grid': ('グリッド', '网格', '格線', '격자', 'الشبكة'),
    'Hand': ('ハンド', '抓手', '抓手', '손', 'اليد'),
    'Hide Items': ('アイテムを隠す', '隐藏道具', '隱藏道具', '아이템 숨기기', 'إخفاء العناصر'),
    'Hide items': ('アイテムを隠す', '隐藏道具', '隱藏道具', '아이템 숨기기', 'إخفاء العناصر'),
    'Hide Objects': ('オブジェクトを隠す', '隐藏物件', '隱藏物件', '오브젝트 숨기기', 'إخفاء الكائنات'),
    'Hide objects': ('オブジェクトを隠す', '隐藏物件', '隱藏物件', '오브젝트 숨기기', 'إخفاء الكائنات'),
    'Hide Tiles': ('タイルを隠す', '隐藏图块', '隱藏圖塊', '타일 숨기기', 'إخفاء البلاطات'),
    'Hide tiles': ('タイルを隠す', '隐藏图块', '隱藏圖塊', '타일 숨기기', 'إخفاء البلاطات'),
    'Import level...': ('コースを読み込む...', '导入关卡...', '匯入關卡...', '코스 가져오기...', 'استيراد مرحلة...'),
    'Import...': ('読み込む...', '导入...', '匯入...', '가져오기...', 'استيراد...'),
    'In game': ('ゲーム内', '游戏内', '遊戲內', '게임 안에서', 'داخل اللعبة'),
    'Inputs': ('入力', '按键', '按鍵', '입력', 'المدخلات'),
    'Inventory': ('持ち物', '物品栏', '物品欄', '인벤토리', 'المخزون'),
    'Keyboard shortcuts': ('キーボードショートカット', '键盘快捷键', '鍵盤快速鍵', '키보드 단축키', 'اختصارات لوحة المفاتيح'),
    'Large': ('大', '大', '大', '크게', 'كبير'),
    'Lock Items': ('アイテムをロック', '锁定道具', '鎖定道具', '아이템 잠금', 'قفل العناصر'),
    'Lock items': ('アイテムをロック', '锁定道具', '鎖定道具', '아이템 잠금', 'قفل العناصر'),
    'Lock Objects': ('オブジェクトをロック', '锁定物件', '鎖定物件', '오브젝트 잠금', 'قفل الكائنات'),
    'Lock objects': ('オブジェクトをロック', '锁定物件', '鎖定物件', '오브젝트 잠금', 'قفل الكائنات'),
    'Lock Tiles': ('タイルをロック', '锁定图块', '鎖定圖塊', '타일 잠금', 'قفل البلاطات'),
    'Lock tiles': ('タイルをロック', '锁定图块', '鎖定圖塊', '타일 잠금', 'قفل البلاطات'),
    'Manage': ('管理', '管理', '管理', '관리', 'إدارة'),
    'Manage...': ('管理...', '管理...', '管理...', '관리...', 'إدارة...'),
    'Mario Maker toolbar': ('マリオメーカー風ツールバー', '马造风格工具栏', '瑪利歐創作家風格工具列', '마리오 메이커 스타일 도구 모음', 'شريط أدوات بأسلوب ماريو ميكر'),
    'Medium': ('中', '中', '中', '중간', 'متوسط'),
    'Narrower': ('せまく', '变窄', '變窄', '좁게', 'أضيق'),
    'New': ('新規', '新建', '新增', '새로 만들기', 'جديد'),
    'New UI': ('新しいUI', '新界面', '新介面', '새 UI', 'واجهة جديدة'),
    'Object list': ('オブジェクト一覧', '物件列表', '物件清單', '오브젝트 목록', 'قائمة الكائنات'),
    'Objects': ('オブジェクト', '物件', '物件', '오브젝트', 'الكائنات'),
    'Open': ('開く', '打开', '開啟', '열기', 'فتح'),
    'Open...': ('開く...', '打开...', '開啟...', '열기...', 'فتح...'),
    'Paste': ('貼り付け', '粘贴', '貼上', '붙여넣기', 'لصق'),
    'Pixel art': ('ドット絵', '像素画', '像素畫', '도트 그림', 'فن البكسل'),
    'Play from the cursor': ('カーソル位置からプレイ', '从光标处开始游玩', '從游標處開始遊玩', '커서 위치부터 플레이', 'العب من المؤشر'),
    'Play in game': ('ゲームでプレイ', '在游戏中游玩', '在遊戲中遊玩', '게임에서 플레이', 'العب داخل اللعبة'),
    'Play-test': ('テストプレイ', '试玩', '試玩', '테스트 플레이', 'تجربة اللعب'),
    'Recent row': ('最近使ったもの', '最近使用', '最近使用', '최근 사용', 'المستخدمة مؤخرًا'),
    'Redo': ('やり直し', '重做', '重做', '다시 실행', 'إعادة'),
    'Reset layout': ('配置をリセット', '重置布局', '重設配置', '배치 초기화', 'إعادة ضبط التخطيط'),
    'Resume': ('再開', '继续', '繼續', '계속하기', 'متابعة'),
    'Save': ('セーブ', '保存', '儲存', '저장', 'حفظ'),
    'Save as': ('名前を付けてセーブ', '另存为', '另存新檔', '다른 이름으로 저장', 'حفظ باسم'),
    'Save as...': ('名前を付けてセーブ...', '另存为...', '另存新檔...', '다른 이름으로 저장...', 'حفظ باسم...'),
    'Select': ('選択', '选择', '選取', '선택', 'تحديد'),
    'Set test start': ('テスト開始地点を設定', '设置试玩起点', '設定試玩起點', '테스트 시작 지점 설정', 'تعيين بداية التجربة'),
    'Shortcuts': ('ショートカット', '快捷键', '快速鍵', '단축키', 'الاختصارات'),
    'Shorter': ('低く', '变矮', '變矮', '낮게', 'أقصر'),
    'Show boundary': ('境界を表示', '显示边界', '顯示邊界', '경계 표시', 'إظهار الحدود'),
    'Show inputs': ('入力を表示', '显示按键', '顯示按鍵', '입력 표시', 'إظهار المدخلات'),
    'Show objects with no art in this style': ('このスタイルに絵がないオブジェクトも表示', '显示此风格中没有图像的物件', '顯示此風格中沒有圖像的物件', '이 스타일에 그림이 없는 오브젝트도 표시', 'إظهار الكائنات التي لا رسم لها في هذا النمط'),
    'Show trail': ('軌跡を表示', '显示轨迹', '顯示軌跡', '궤적 표시', 'إظهار الأثر'),
    'Show unfinished objects': ('未完成のオブジェクトを表示', '显示未完成的物件', '顯示未完成的物件', '미완성 오브젝트 표시', 'إظهار الكائنات غير المكتملة'),
    'Small': ('小', '小', '小', '작게', 'صغير'),
    'Smooth UI font': ('なめらかなUIフォント', '平滑界面字体', '平滑介面字型', '부드러운 UI 글꼴', 'خط واجهة ناعم'),
    'Stage': ('ステージ', '关卡', '關卡', '스테이지', 'المرحلة'),
    'Stage settings': ('ステージ設定', '关卡设置', '關卡設定', '스테이지 설정', 'إعدادات المرحلة'),
    'Stage settings...': ('ステージ設定...', '关卡设置...', '關卡設定...', '스테이지 설정...', 'إعدادات المرحلة...'),
    'Start test': ('テスト開始', '开始试玩', '開始試玩', '테스트 시작', 'بدء التجربة'),
    'Style and theme...': ('スタイルとテーマ...', '风格与主题...', '風格與主題...', '스타일과 테마...', 'النمط والسمة...'),
    'Taller': ('高く', '变高', '變高', '높게', 'أطول'),
    'Test from start': ('最初からテスト', '从头试玩', '從頭試玩', '처음부터 테스트', 'التجربة من البداية'),
    'Test inputs': ('テストの入力', '试玩按键', '試玩按鍵', '테스트 입력', 'مدخلات التجربة'),
    'Test start': ('テスト開始地点', '试玩起点', '試玩起點', '테스트 시작 지점', 'بداية التجربة'),
    'Test trail': ('テストの軌跡', '试玩轨迹', '試玩軌跡', '테스트 궤적', 'أثر التجربة'),
    'Theme': ('テーマ', '主题', '主題', '테마', 'السمة'),
    'Trail': ('軌跡', '轨迹', '軌跡', '궤적', 'الأثر'),
    'UI scale: Large': ('UIサイズ：大', '界面大小：大', '介面大小：大', 'UI 크기: 크게', 'حجم الواجهة: كبير'),
    'UI scale: Medium': ('UIサイズ：中', '界面大小：中', '介面大小：中', 'UI 크기: 중간', 'حجم الواجهة: متوسط'),
    'UI scale: Small': ('UIサイズ：小', '界面大小：小', '介面大小：小', 'UI 크기: 작게', 'حجم الواجهة: صغير'),
    'Undo': ('元に戻す', '撤销', '復原', '실행 취소', 'تراجع'),
    'Upload level online': ('コースをオンラインに投稿', '上传关卡', '上傳關卡', '코스 온라인 업로드', 'رفع المرحلة على الإنترنت'),
    'Wider': ('ひろく', '变宽', '變寬', '넓게', 'أعرض'),
    'Zoom +': ('ズーム +', '缩放 +', '縮放 +', '확대 +', 'تكبير +'),
    'Zoom -': ('ズーム -', '缩放 -', '縮放 -', '축소 -', 'تصغير -'),
    'Zoom 100%': ('ズーム 100%', '缩放 100%', '縮放 100%', '배율 100%', 'تكبير 100%'),
    'Zoom in': ('ズームイン', '放大', '放大', '확대', 'تكبير'),
    'Zoom out': ('ズームアウト', '缩小', '縮小', '축소', 'تصغير'),
}

# Options and title (game/states/OptionsScreen.cpp, TitleScreen.cpp): every language.
ALL = ['es', 'fr', 'de', 'it', 'pt', 'nl', 'ja', 'zh-Hans', 'zh-Hant', 'ko', 'ar']
UI = {
    # Options rows
    'Music': ('Música', 'Musique', 'Musik', 'Musica', 'Música', 'Muziek', 'BGM', '音乐', '音樂', '배경음악', 'الموسيقى'),
    'Sound effects': ('Efectos de sonido', 'Effets sonores', 'Soundeffekte', 'Effetti sonori', 'Efeitos sonoros', 'Geluidseffecten', '効果音', '音效', '音效', '효과음', 'المؤثرات الصوتية'),
    '3D depth': ('Profundidad 3D', 'Profondeur 3D', '3D-Tiefe', 'Profondità 3D', 'Profundidade 3D', '3D-diepte', '3Dの深さ', '3D深度', '3D深度', '3D 깊이', 'عمق ثلاثي الأبعاد'),
    '3D effect': ('Efecto 3D', 'Effet 3D', '3D-Effekt', 'Effetto 3D', 'Efeito 3D', '3D-effect', '3D表示', '3D效果', '3D效果', '3D 효과', 'تأثير ثلاثي الأبعاد'),
    'Window size': ('Tamaño de ventana', 'Taille de la fenêtre', 'Fenstergröße', 'Dimensione finestra', 'Tamanho da janela', 'Venstergrootte', 'ウィンドウサイズ', '窗口大小', '視窗大小', '창 크기', 'حجم النافذة'),
    'Full screen': ('Pantalla completa', 'Plein écran', 'Vollbild', 'Schermo intero', 'Tela cheia', 'Volledig scherm', 'フルスクリーン', '全屏', '全螢幕', '전체 화면', 'ملء الشاشة'),
    'UI size': ('Tamaño de la interfaz', "Taille de l'interface", 'UI-Größe', 'Dimensione interfaccia', 'Tamanho da interface', 'UI-grootte', 'UIサイズ', '界面大小', '介面大小', 'UI 크기', 'حجم الواجهة'),
    'View': ('Vista', 'Vue', 'Ansicht', 'Visuale', 'Visão', 'Weergave', '表示', '视图', '檢視', '화면', 'العرض'),
    'Skip stage intro': ('Saltar intro de nivel', "Passer l'intro du niveau", 'Level-Intro überspringen', 'Salta intro livello', 'Pular intro da fase', 'Level-intro overslaan', 'ステージ紹介を飛ばす', '跳过关卡开场', '跳過關卡開場', '스테이지 소개 건너뛰기', 'تخطي مقدمة المرحلة'),
    'HD textures': ('Texturas HD', 'Textures HD', 'HD-Texturen', 'Texture HD', 'Texturas HD', 'HD-texturen', 'HDテクスチャ', '高清纹理', '高畫質材質', 'HD 텍스처', 'خامات عالية الدقة'),
    'Reduce motion': ('Reducir movimiento', 'Réduire les animations', 'Bewegung reduzieren', 'Riduci movimento', 'Reduzir movimento', 'Minder beweging', '動きを減らす', '减少动态效果', '減少動態效果', '움직임 줄이기', 'تقليل الحركة'),
    'Helper tips (Bloq)': ('Consejos de Bloq', 'Astuces de Bloq', 'Tipps von Bloq', 'Consigli di Bloq', 'Dicas do Bloq', 'Tips van Bloq', 'ブロックのヒント (Bloq)', '提示助手 (Bloq)', '提示助手 (Bloq)', '도우미 팁 (Bloq)', 'نصائح المساعد (Bloq)'),
    'Show hitboxes': ('Mostrar colisiones', 'Afficher les hitbox', 'Hitboxen zeigen', 'Mostra hitbox', 'Mostrar hitboxes', 'Hitboxen tonen', '当たり判定を表示', '显示判定框', '顯示判定框', '히트박스 표시', 'إظهار مربعات الاصطدام'),
    'Pixel grid': ('Rejilla de píxeles', 'Grille de pixels', 'Pixelraster', 'Griglia pixel', 'Grade de pixels', 'Pixelraster', 'ドットの表示', '像素网格', '像素格線', '도트 표시', 'شبكة البكسل'),
    'Frame rate': ('Fotogramas por segundo', "Fréquence d'images", 'Bildrate', 'Frame rate', 'Taxa de quadros', 'Framerate', 'フレームレート', '帧率', '影格率', '프레임 레이트', 'معدل الإطارات'),
    'VSync': ('VSync', 'VSync', 'VSync', 'VSync', 'VSync', 'VSync', '垂直同期', '垂直同步', '垂直同步', '수직 동기화', 'المزامنة الرأسية'),
    'HUD style': ('Estilo del HUD', 'Style du HUD', 'HUD-Stil', 'Stile HUD', 'Estilo do HUD', 'HUD-stijl', 'HUDのスタイル', 'HUD风格', 'HUD風格', 'HUD 스타일', 'نمط الواجهة'),
    'Camera': ('Cámara', 'Caméra', 'Kamera', 'Telecamera', 'Câmera', 'Camera', 'カメラ', '镜头', '鏡頭', '카메라', 'الكاميرا'),
    'Character': ('Personaje', 'Personnage', 'Figur', 'Personaggio', 'Personagem', 'Personage', 'キャラクター', '角色', '角色', '캐릭터', 'الشخصية'),
    'Check for updates': ('Buscar actualizaciones', 'Vérifier les mises à jour', 'Nach Updates suchen', 'Cerca aggiornamenti', 'Procurar atualizações', 'Zoeken naar updates', 'アップデートを確認', '检查更新', '檢查更新', '업데이트 확인', 'التحقق من التحديثات'),
    'Discord server pictures': ('Imágenes del servidor de Discord', 'Images du serveur Discord', 'Bilder vom Discord-Server', 'Immagini del server Discord', 'Imagens do servidor Discord', 'Afbeeldingen van de Discord-server', 'Discordサーバーの画像', 'Discord服务器图片', 'Discord伺服器圖片', 'Discord 서버 이미지', 'صور خادم ديسكورد'),
    'Text outline': ('Contorno del texto', 'Contour du texte', 'Textumriss', 'Contorno testo', 'Contorno do texto', 'Tekstrand', '文字のふちどり', '文字描边', '文字描邊', '글자 테두리', 'إطار النص'),
    'Language': ('Idioma', 'Langue', 'Sprache', 'Lingua', 'Idioma', 'Taal', '言語 / Language', '语言 / Language', '語言 / Language', '언어 / Language', 'اللغة / Language'),
    'Accent colour': ('Color de acento', "Couleur d'accent", 'Akzentfarbe', 'Colore principale', 'Cor de destaque', 'Accentkleur', 'アクセントカラー', '强调色', '強調色', '강조 색', 'لون التمييز'),
    'Menu look': ('Aspecto del menú', 'Style des menus', 'Menü-Aussehen', 'Aspetto menu', 'Visual do menu', 'Menustijl', 'メニューの見た目', '菜单外观', '選單外觀', '메뉴 모양', 'شكل القائمة'),
    'UI theme': ('Tema de la interfaz', "Thème de l'interface", 'UI-Thema', 'Tema interfaccia', 'Tema da interface', 'UI-thema', 'UIテーマ', '界面主题', '介面主題', 'UI 테마', 'سمة الواجهة'),
    'Profile': ('Perfil', 'Profil', 'Profil', 'Profilo', 'Perfil', 'Profiel', 'プロフィール', '个人资料', '個人檔案', '프로필', 'الملف الشخصي'),
    'Server': ('Servidor', 'Serveur', 'Server', 'Server', 'Servidor', 'Server', 'サーバー', '服务器', '伺服器', '서버', 'الخادم'),
    "What's new": ('Novedades', 'Nouveautés', 'Neuigkeiten', 'Novità', 'Novidades', 'Wat is er nieuw', '更新情報', '更新内容', '更新內容', '새로운 소식', 'ما الجديد'),
    'Tutorial': ('Tutorial', 'Tutoriel', 'Tutorial', 'Tutorial', 'Tutorial', 'Uitleg', 'チュートリアル', '教程', '教學', '튜토리얼', 'الدليل التعليمي'),
    'Controls and bindings': ('Controles y botones', 'Commandes et touches', 'Steuerung und Belegung', 'Comandi e tasti', 'Controles e botões', 'Besturing en toetsen', '操作とボタン設定', '操作与按键设置', '操作與按鍵設定', '조작 및 키 설정', 'التحكم والأزرار'),
    # Options tabs and sections
    'Game': ('Juego', 'Jeu', 'Spiel', 'Gioco', 'Jogo', 'Spel', 'ゲーム', '游戏', '遊戲', '게임', 'اللعبة'),
    'Video': ('Vídeo', 'Vidéo', 'Video', 'Video', 'Vídeo', 'Beeld', '映像', '画面', '畫面', '화면', 'الصورة'),
    'Audio': ('Audio', 'Audio', 'Audio', 'Audio', 'Áudio', 'Geluid', 'サウンド', '声音', '聲音', '사운드', 'الصوت'),
    'Controls': ('Controles', 'Commandes', 'Steuerung', 'Comandi', 'Controles', 'Besturing', '操作', '操作', '操作', '조작', 'التحكم'),
    'Online': ('En línea', 'En ligne', 'Online', 'Online', 'Online', 'Online', 'オンライン', '在线', '線上', '온라인', 'عبر الإنترنت'),
    'Accessibility': ('Accesibilidad', 'Accessibilité', 'Barrierefreiheit', 'Accessibilità', 'Acessibilidade', 'Toegankelijkheid', 'アクセシビリティ', '辅助功能', '協助工具', '접근성', 'سهولة الاستخدام'),
    'ACCOUNT': ('CUENTA', 'COMPTE', 'KONTO', 'ACCOUNT', 'CONTA', 'ACCOUNT', 'アカウント', '账户', '帳號', '계정', 'الحساب'),
    'COMFORT': ('COMODIDAD', 'CONFORT', 'KOMFORT', 'COMFORT', 'CONFORTO', 'COMFORT', '快適さ', '舒适', '舒適', '편의', 'الراحة'),
    'GENERAL': ('GENERAL', 'GÉNÉRAL', 'ALLGEMEIN', 'GENERALE', 'GERAL', 'ALGEMEEN', '全般', '常规', '一般', '일반', 'عام'),
    'HELP': ('AYUDA', 'AIDE', 'HILFE', 'AIUTO', 'AJUDA', 'HULP', 'ヘルプ', '帮助', '說明', '도움말', 'المساعدة'),
    'INPUT': ('ENTRADA', 'ENTRÉES', 'EINGABE', 'INPUT', 'ENTRADA', 'INVOER', '入力', '输入', '輸入', '입력', 'الإدخال'),
    'LANGUAGE': ('IDIOMA', 'LANGUE', 'SPRACHE', 'LINGUA', 'IDIOMA', 'TAAL', '言語', '语言', '語言', '언어', 'اللغة'),
    'LEVELS': ('NIVELES', 'NIVEAUX', 'LEVEL', 'LIVELLI', 'FASES', 'LEVELS', 'コース', '关卡', '關卡', '코스', 'المراحل'),
    'LIVE PREVIEW': ('VISTA PREVIA', 'APERÇU', 'VORSCHAU', 'ANTEPRIMA', 'PRÉVIA', 'VOORBEELD', 'プレビュー', '实时预览', '即時預覽', '미리 보기', 'معاينة مباشرة'),
    'LOOK': ('ASPECTO', 'APPARENCE', 'AUSSEHEN', 'ASPETTO', 'VISUAL', 'UITERLIJK', '見た目', '外观', '外觀', '모양', 'المظهر'),
    'PERFORMANCE': ('RENDIMIENTO', 'PERFORMANCES', 'LEISTUNG', 'PRESTAZIONI', 'DESEMPENHO', 'PRESTATIES', 'パフォーマンス', '性能', '效能', '성능', 'الأداء'),
    'PICTURE': ('IMAGEN', 'IMAGE', 'BILD', 'IMMAGINE', 'IMAGEM', 'BEELD', '画質', '画面', '畫面', '화질', 'الصورة'),
    'PLAY': ('JUEGO', 'JEU', 'SPIEL', 'GIOCO', 'JOGO', 'SPELEN', 'プレイ', '游玩', '遊玩', '플레이', 'اللعب'),
    'VOLUME': ('VOLUMEN', 'VOLUME', 'LAUTSTÄRKE', 'VOLUME', 'VOLUME', 'VOLUME', '音量', '音量', '音量', '음량', 'مستوى الصوت'),
    'WINDOW': ('VENTANA', 'FENÊTRE', 'FENSTER', 'FINESTRA', 'JANELA', 'VENSTER', 'ウィンドウ', '窗口', '視窗', '창', 'النافذة'),
    # Option values and buttons
    'On': ('Sí', 'Oui', 'An', 'Sì', 'Sim', 'Aan', 'オン', '开', '開', '켜기', 'تشغيل'),
    'Off': ('No', 'Non', 'Aus', 'No', 'Não', 'Uit', 'オフ', '关', '關', '끄기', 'إيقاف'),
    'Auto': ('Auto', 'Auto', 'Auto', 'Auto', 'Auto', 'Auto', '自動', '自动', '自動', '자동', 'تلقائي'),
    'Normal': ('Normal', 'Normal', 'Normal', 'Normale', 'Normal', 'Normaal', '普通', '普通', '普通', '보통', 'عادي'),
    'Retro': ('Retro', 'Rétro', 'Retro', 'Retrò', 'Retrô', 'Retro', 'レトロ', '复古', '復古', '레트로', 'كلاسيكي'),
    'Smooth': ('Suave', 'Lisse', 'Glatt', 'Morbido', 'Suave', 'Glad', 'なめらか', '平滑', '平滑', '부드럽게', 'ناعم'),
    'Original': ('Original', 'Original', 'Original', 'Originale', 'Original', 'Origineel', 'オリジナル', '原版', '原版', '오리지널', 'الأصلي'),
    'Revival': ('Revival', 'Revival', 'Revival', 'Revival', 'Revival', 'Revival', 'リバイバル', '复刻版', '復刻版', '리바이벌', 'الإحياء'),
    'Modern': ('Moderno', 'Moderne', 'Modern', 'Moderno', 'Moderno', 'Modern', 'モダン', '现代', '現代', '모던', 'حديث'),
    'Classic': ('Clásico', 'Classique', 'Klassisch', 'Classico', 'Clássico', 'Klassiek', 'クラシック', '经典', '經典', '클래식', 'كلاسيكي'),
    'Per game': ('Por juego', 'Par jeu', 'Je Spiel', 'Per gioco', 'Por jogo', 'Per spel', 'ゲームごと', '按游戏', '依遊戲', '게임별', 'حسب اللعبة'),
    'Multiverse': ('Multiverse', 'Multiverse', 'Multiverse', 'Multiverse', 'Multiverse', 'Multiverse', 'マルチバース', '多元宇宙', '多元宇宙', '멀티버스', 'الأكوان المتعددة'),
    'Monitor': ('Monitor', 'Écran', 'Monitor', 'Monitor', 'Monitor', 'Monitor', 'モニター', '显示器', '螢幕', '모니터', 'الشاشة'),
    'Unlimited': ('Sin límite', 'Illimité', 'Unbegrenzt', 'Illimitato', 'Ilimitado', 'Onbeperkt', '無制限', '无限制', '無限制', '무제한', 'غير محدود'),
    'Before': ('Antes', 'Avant', 'Vorher', 'Prima', 'Antes', 'Voor', '変更前', '之前', '之前', '이전', 'قبل'),
    'Now': ('Ahora', 'Maintenant', 'Jetzt', 'Ora', 'Agora', 'Nu', '変更後', '现在', '現在', '지금', 'الآن'),
    'Options': ('Opciones', 'Options', 'Optionen', 'Opzioni', 'Opções', 'Opties', 'オプション', '选项', '選項', '옵션', 'الخيارات'),
    'Back': ('Atrás', 'Retour', 'Zurück', 'Indietro', 'Voltar', 'Terug', 'もどる', '返回', '返回', '뒤로', 'رجوع'),
    'Done': ('Listo', 'Terminé', 'Fertig', 'Fatto', 'Pronto', 'Klaar', '完了', '完成', '完成', '완료', 'تم'),
    'Reset tab': ('Restablecer pestaña', "Réinitialiser l'onglet", 'Tab zurücksetzen', 'Ripristina scheda', 'Redefinir aba', 'Tabblad herstellen', 'このタブを初期化', '重置此页', '重設此頁', '탭 초기화', 'إعادة ضبط التبويب'),
    'Reset section': ('Restablecer sección', 'Réinitialiser la section', 'Abschnitt zurücksetzen', 'Ripristina sezione', 'Redefinir seção', 'Sectie herstellen', 'この項目を初期化', '重置此部分', '重設此部分', '항목 초기화', 'إعادة ضبط القسم'),
    'Keyboard and pads': ('Teclado y mandos', 'Clavier et manettes', 'Tastatur und Controller', 'Tastiera e controller', 'Teclado e controles', 'Toetsenbord en controllers', 'キーボードとコントローラー', '键盘和手柄', '鍵盤和手把', '키보드와 컨트롤러', 'لوحة المفاتيح ووحدات التحكم'),
    'Name, flag, avatar': ('Nombre, bandera, avatar', 'Nom, drapeau, avatar', 'Name, Flagge, Avatar', 'Nome, bandiera, avatar', 'Nome, bandeira, avatar', 'Naam, vlag, avatar', '名前・国旗・アバター', '名字、旗帜、头像', '名字、旗幟、頭像', '이름, 국기, 아바타', 'الاسم والعلم والصورة الرمزية'),
    # Title screen
    'ADVENTURE': ('AVENTURA', 'AVENTURE', 'ABENTEUER', 'AVVENTURA', 'AVENTURA', 'AVONTUUR', 'アドベンチャー', '冒险', '冒險', '어드벤처', 'المغامرة'),
    'CONTINUE': ('CONTINUAR', 'CONTINUER', 'WEITER', 'CONTINUA', 'CONTINUAR', 'DOORGAAN', 'つづきから', '继续', '繼續', '이어하기', 'متابعة'),
    'STAGE PACK': ('PACK DE NIVELES', 'PACK DE NIVEAUX', 'LEVELPAKET', 'PACCHETTO LIVELLI', 'PACOTE DE FASES', 'LEVELPAKKET', 'ステージパック', '关卡包', '關卡包', '스테이지 팩', 'حزمة المراحل'),
    'CHALLENGE': ('DESAFÍO', 'DÉFI', 'HERAUSFORDERUNG', 'SFIDA', 'DESAFIO', 'UITDAGING', 'チャレンジ', '挑战', '挑戰', '챌린지', 'التحدي'),
    'EDITOR': ('EDITOR', 'ÉDITEUR', 'EDITOR', 'EDITOR', 'EDITOR', 'EDITOR', 'エディター', '编辑器', '編輯器', '에디터', 'المحرر'),
    'OPTIONS': ('OPCIONES', 'OPTIONS', 'OPTIONEN', 'OPZIONI', 'OPÇÕES', 'OPTIES', 'オプション', '选项', '選項', '옵션', 'الخيارات'),
    'CREDITS': ('CRÉDITOS', 'CRÉDITS', 'MITWIRKENDE', 'RICONOSCIMENTI', 'CRÉDITOS', 'MAKERS', 'クレジット', '制作人员', '製作人員', '크레딧', 'الشكر'),
    'CLOSE GAME': ('SALIR DEL JUEGO', 'QUITTER LE JEU', 'SPIEL BEENDEN', 'ESCI DAL GIOCO', 'FECHAR O JOGO', 'SPEL AFSLUITEN', 'ゲームを終了', '退出游戏', '離開遊戲', '게임 종료', 'إغلاق اللعبة'),
    'Credits': ('Créditos', 'Crédits', 'Mitwirkende', 'Riconoscimenti', 'Créditos', 'Makers', 'クレジット', '制作人员', '製作人員', '크레딧', 'الشكر'),
    'Player': ('Jugador', 'Joueur', 'Spieler', 'Giocatore', 'Jogador', 'Speler', 'プレイヤー', '玩家', '玩家', '플레이어', 'اللاعب'),
    'Local player': ('Jugador local', 'Joueur local', 'Lokaler Spieler', 'Giocatore locale', 'Jogador local', 'Lokale speler', 'ローカルプレイヤー', '本地玩家', '本機玩家', '로컬 플레이어', 'لاعب محلي'),
    'PRESS ANY KEY TO START': ('PULSA UNA TECLA PARA EMPEZAR', 'APPUIE SUR UNE TOUCHE', 'DRÜCKE EINE TASTE', 'PREMI UN TASTO PER INIZIARE', 'APERTE UMA TECLA PARA COMEÇAR', 'DRUK OP EEN TOETS', 'なにかキーをおしてね', '按任意键开始', '按任意鍵開始', '아무 키나 눌러 시작', 'اضغط أي مفتاح للبدء'),
    'PRESS ANY BUTTON TO START': ('PULSA UN BOTÓN PARA EMPEZAR', 'APPUIE SUR UN BOUTON', 'DRÜCKE EINE TASTE', 'PREMI UN PULSANTE PER INIZIARE', 'APERTE UM BOTÃO PARA COMEÇAR', 'DRUK OP EEN KNOP', 'なにかボタンをおしてね', '按任意按钮开始', '按任意按鈕開始', '아무 버튼이나 눌러 시작', 'اضغط أي زر للبدء'),
    'Classic Adventure: 1-1 to 8-4, 3 save slots': ('Aventura clásica: 1-1 a 8-4, 3 ranuras', 'Aventure classique : 1-1 à 8-4, 3 sauvegardes', 'Klassisches Abenteuer: 1-1 bis 8-4, 3 Spielstände', 'Avventura classica: da 1-1 a 8-4, 3 salvataggi', 'Aventura clássica: 1-1 a 8-4, 3 saves', 'Klassiek avontuur: 1-1 t/m 8-4, 3 opslagplekken', 'クラシックアドベンチャー：1-1〜8-4、セーブ3つ', '经典冒险：1-1 到 8-4，3 个存档', '經典冒險：1-1 到 8-4，3 個存檔', '클래식 어드벤처: 1-1부터 8-4까지, 저장 3칸', 'المغامرة الكلاسيكية: من 1-1 إلى 8-4، 3 خانات حفظ'),
    'Carry on with a saved game': ('Sigue tu partida guardada', 'Reprends ta partie', 'Gespeichertes Spiel fortsetzen', 'Continua una partita salvata', 'Continue um jogo salvo', 'Ga verder met een opgeslagen spel', 'セーブしたところから遊ぶ', '继续已保存的游戏', '繼續已儲存的遊戲', '저장한 게임 이어하기', 'تابع لعبة محفوظة'),
    'Your levels, game levels, online': ('Tus niveles, los del juego, en línea', 'Tes niveaux, ceux du jeu, en ligne', 'Deine Level, Spiel-Level, online', 'I tuoi livelli, quelli del gioco, online', 'Suas fases, as do jogo, online', 'Jouw levels, spellevels, online', '自分のコース・ゲームのコース・オンライン', '你的关卡、游戏关卡、在线关卡', '你的關卡、遊戲關卡、線上關卡', '내 코스, 게임 코스, 온라인', 'مراحلك ومراحل اللعبة وعبر الإنترنت'),
    'Play a pack of stages': ('Juega un pack de niveles', 'Joue un pack de niveaux', 'Ein Levelpaket spielen', 'Gioca un pacchetto di livelli', 'Jogue um pacote de fases', 'Speel een levelpakket', 'ステージパックで遊ぶ', '游玩关卡包', '遊玩關卡包', '스테이지 팩 플레이', 'العب حزمة مراحل'),
    'Clear stages under special rules': ('Supera niveles con reglas especiales', 'Termine des niveaux avec des règles spéciales', 'Level mit Sonderregeln schaffen', 'Supera livelli con regole speciali', 'Vença fases com regras especiais', 'Haal levels met speciale regels', '特別ルールでステージをクリア', '在特殊规则下通关', '在特殊規則下過關', '특별 규칙으로 스테이지 클리어', 'اجتز المراحل بقواعد خاصة'),
    'Build and test your stages': ('Crea y prueba tus niveles', 'Crée et teste tes niveaux', 'Eigene Level bauen und testen', 'Crea e prova i tuoi livelli', 'Crie e teste suas fases', 'Bouw en test je levels', 'ステージを作ってテスト', '制作并试玩你的关卡', '製作並試玩你的關卡', '스테이지를 만들고 테스트', 'اصنع مراحلك وجربها'),
    'Sound, window and controls': ('Sonido, ventana y controles', 'Son, fenêtre et commandes', 'Ton, Fenster und Steuerung', 'Audio, finestra e comandi', 'Som, janela e controles', 'Geluid, venster en besturing', 'サウンド・画面・操作', '声音、窗口和操作', '聲音、視窗和操作', '사운드, 화면, 조작', 'الصوت والنافذة والتحكم'),
    'Who made the game': ('Quién hizo el juego', 'Qui a fait le jeu', 'Wer das Spiel gemacht hat', 'Chi ha creato il gioco', 'Quem fez o jogo', 'Wie het spel maakten', 'ゲームを作った人たち', '游戏制作人员', '遊戲製作人員', '게임을 만든 사람들', 'من صنع اللعبة'),
    'Back to the desktop': ('Volver al escritorio', 'Retour au bureau', 'Zurück zum Desktop', 'Torna al desktop', 'Voltar à área de trabalho', 'Terug naar het bureaublad', 'デスクトップにもどる', '返回桌面', '返回桌面', '바탕화면으로', 'العودة إلى سطح المكتب'),
    'Screenshots': ('Capturas', "Captures d'écran", 'Screenshots', 'Screenshot', 'Capturas de tela', 'Schermafbeeldingen', 'スクリーンショット', '截图', '截圖', '스크린샷', 'لقطات الشاشة'),
    'Mail': ('Correo', 'Courrier', 'Post', 'Posta', 'Correio', 'Post', 'メール', '邮件', '郵件', '메일', 'البريد'),
    'Messages': ('Mensajes', 'Messages', 'Nachrichten', 'Messaggi', 'Mensagens', 'Berichten', 'メッセージ', '消息', '訊息', '메시지', 'الرسائل'),
}


def write(path, code, data, s):
    data['strings'] = dict(sorted(s.items()))
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(data, f, ensure_ascii=False, indent=1)
        f.write('\n')
    print(code, len(data['strings']))


def main():
    for k, v in EDITOR.items():
        assert len(v) == len(NEW), k
    for k, v in UI.items():
        assert len(v) == len(ALL), k
    os.makedirs(LANG_DIR, exist_ok=True)
    for code, name in NAMES.items():
        path = os.path.join(LANG_DIR, code + '.json')
        data = {'name': name, 'strings': {}}
        if os.path.exists(path):
            with open(path, encoding='utf-8') as f:
                data = json.load(f)
        data['name'] = name
        s = data.setdefault('strings', {})
        if code in NEW:
            i = NEW.index(code)
            for en, tr in EDITOR.items():
                s[en] = tr[i]
        i = ALL.index(code)
        for en, tr in UI.items():
            if tr[i] != en:
                s[en] = tr[i]
        write(path, code, data, s)
    # 2.0: seven more languages, one line per phrase in tools/lang/north_east.txt (English|et|fi|hu|pl|ru|sr|uk).
    codes = ['et', 'fi', 'hu', 'pl', 'ru', 'sr', 'uk']
    with open(os.path.join(ROOT, 'tools', 'lang', 'north_east.txt'), encoding='utf-8') as f:
        rows = [line.rstrip('\n').split('|') for line in f if line.strip()]
    assert all(len(r) == 8 for r in rows), [r[0] for r in rows if len(r) != 8]
    for i, code in enumerate(codes):
        path = os.path.join(LANG_DIR, code + '.json')
        s = {r[0]: r[i + 1] for r in rows[1:]}
        write(path, code, {'name': rows[0][i + 1]}, s)


if __name__ == '__main__':
    main()
