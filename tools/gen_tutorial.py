#!/usr/bin/env python3
"""Tutorial texts for every lab. Writes tools/tutorial.tsv (key|en|sr|es|fr|de|zh) and src/gui/tutorial_data.inc.
usage: python3 tools/gen_tutorial.py  then  python3 tools/addlang7.py tools/tutorial.tsv"""
import os
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# lab id -> list of steps; each step = (title, body) for each language: dict(en=, sr=, es=, fr=, de=, zh=)
L = {}
def S(lab, en, sr, es, fr, de, zh):
    L.setdefault(lab, []).append(dict(en=en, sr=sr, es=es, fr=fr, de=de, zh=zh))

# ---------------------------------------------------------------- sandbox
S('sandbox', ('Pick a scene', 'Choose a ready-made scene in the list on the left, or press New to start from an empty floor. Everything you see is a real physical object.'),
  ('Izaberi scenu', 'Izaberi gotovu scenu iz liste levo ili pritisni New da počneš od praznog poda. Sve što vidiš je pravi fizički objekat.'),
  ('Elige una escena', 'Elige una escena lista en la lista de la izquierda o pulsa New para empezar con un suelo vacío. Todo lo que ves es un objeto físico real.'),
  ('Choisis une scène', 'Choisis une scène toute prête dans la liste à gauche, ou appuie sur New pour partir d\'un sol vide. Tout ce que tu vois est un vrai objet physique.'),
  ('Szene wählen', 'Wähle links eine fertige Szene oder drücke New, um mit leerem Boden zu beginnen. Alles, was du siehst, ist ein echtes physikalisches Objekt.'),
  ('选择场景', '在左侧列表中选一个现成的场景,或点击“新建”从空地面开始。你看到的一切都是真实的物理对象。'))
S('sandbox', ('Add things and move them', 'Use the Add panel for shapes, ropes, springs, charges and magnets. Click an object to select it and drag it; Shift+click or a rubber band selects several.'),
  ('Dodaj stvari i pomeraj ih', 'U panelu Add su oblici, užad, opruge, naelektrisanja i magneti. Klikni objekat da ga izabereš i prevuci ga; Shift+klik ili okvir bira više njih.'),
  ('Añade cosas y muévelas', 'Usa el panel Add para formas, cuerdas, muelles, cargas e imanes. Haz clic en un objeto para seleccionarlo y arrástralo; Shift+clic o un marco selecciona varios.'),
  ('Ajoute et déplace', 'Le panneau Add propose formes, cordes, ressorts, charges et aimants. Clique sur un objet pour le sélectionner et fais-le glisser ; Maj+clic ou un cadre en sélectionne plusieurs.'),
  ('Dinge hinzufügen und bewegen', 'Im Add-Bereich findest du Formen, Seile, Federn, Ladungen und Magnete. Klicke ein Objekt an und ziehe es; Umschalt+Klick oder ein Rahmen wählt mehrere.'),
  ('添加并移动物体', '在“添加”面板中放置形状、绳索、弹簧、电荷和磁铁。点击物体选中并拖动;Shift+点击或框选可选多个。'))
S('sandbox', ('Change the numbers', 'The Inspector on the right edits mass, size, velocity, friction, bounce and charge. On the canvas: Shift+drag sets a velocity arrow, Ctrl+drag sets an applied force.'),
  ('Menjaj brojeve', 'Inspektor desno menja masu, veličinu, brzinu, trenje, odbijanje i naelektrisanje. Na platnu: Shift+prevlačenje postavlja strelicu brzine, Ctrl+prevlačenje primenjenu silu.'),
  ('Cambia los números', 'El Inspector de la derecha edita masa, tamaño, velocidad, rozamiento, rebote y carga. En el lienzo: Shift+arrastrar fija una flecha de velocidad, Ctrl+arrastrar una fuerza aplicada.'),
  ('Change les nombres', 'L\'inspecteur à droite modifie masse, taille, vitesse, frottement, rebond et charge. Sur le canevas : Maj+glisser définit une flèche de vitesse, Ctrl+glisser une force appliquée.'),
  ('Zahlen ändern', 'Der Inspektor rechts ändert Masse, Größe, Geschwindigkeit, Reibung, Sprungkraft und Ladung. Auf der Fläche: Umschalt+Ziehen setzt einen Geschwindigkeitspfeil, Strg+Ziehen eine äußere Kraft.'),
  ('修改数值', '右侧的检查器可修改质量、大小、速度、摩擦、弹性和电荷。在画布上:Shift+拖动设置速度箭头,Ctrl+拖动设置施加的力。'))
S('sandbox', ('Play, pause and look at the forces', 'Space starts and stops, R resets, the dot key does one step, and the time slider can be dragged backwards. Tick vectors in the table on the right to see weight, normal force, friction and more.'),
  ('Pusti, pauziraj i gledaj sile', 'Space pokreće i zaustavlja, R resetuje, tačka radi jedan korak, a klizač vremena može da se vuče unazad. Čekiraj vektore u tabeli desno da vidiš težinu, normalnu silu, trenje i ostalo.'),
  ('Reproduce, pausa y mira las fuerzas', 'Espacio inicia y detiene, R reinicia, la tecla punto da un paso y el control de tiempo se puede arrastrar hacia atrás. Marca vectores en la tabla de la derecha para ver peso, normal, rozamiento y más.'),
  ('Lance, pause, regarde les forces', 'Espace démarre et arrête, R remet à zéro, la touche point fait un pas, et le curseur de temps se tire en arrière. Coche des vecteurs dans le tableau à droite pour voir poids, normale, frottement, etc.'),
  ('Abspielen, pausieren, Kräfte ansehen', 'Leertaste startet und stoppt, R setzt zurück, die Punkt-Taste macht einen Schritt, und der Zeitregler lässt sich rückwärts ziehen. Hake Vektoren in der Tabelle rechts an, um Gewicht, Normalkraft, Reibung u. a. zu sehen.'),
  ('播放、暂停并查看力', 'Space 开始/停止,R 重置,句点键单步,时间滑块可向后拖动。在右侧表格中勾选向量,即可看到重力、法向力、摩擦力等。'))

# ---------------------------------------------------------------- formulas
S('formulas', ('Find a formula', 'Choose a topic on the left or type in the search box. Click a formula in the middle list to open it.'),
  ('Nađi formulu', 'Izaberi temu levo ili ukucaj u polje za pretragu. Klikni formulu u srednjoj listi da je otvoriš.'),
  ('Encuentra una fórmula', 'Elige un tema a la izquierda o escribe en el buscador. Haz clic en una fórmula de la lista central para abrirla.'),
  ('Trouve une formule', 'Choisis un thème à gauche ou tape dans la recherche. Clique sur une formule de la liste centrale pour l\'ouvrir.'),
  ('Formel finden', 'Wähle links ein Thema oder tippe in das Suchfeld. Klicke eine Formel in der mittleren Liste an, um sie zu öffnen.'),
  ('查找公式', '在左侧选择主题或在搜索框中输入。点击中间列表中的公式即可打开。'))
S('formulas', ('Solve for any variable', 'In the calculator, the round button picks the unknown. Type numbers into the other fields and the result appears with every step written out.'),
  ('Reši po bilo kojoj promenljivoj', 'U kalkulatoru okruglo dugme bira nepoznatu. Upiši brojeve u ostala polja i rezultat se pojavljuje sa svim koracima.'),
  ('Despeja cualquier variable', 'En la calculadora, el botón redondo elige la incógnita. Escribe números en los demás campos y el resultado aparece con todos los pasos.'),
  ('Résous pour n\'importe quelle variable', 'Dans la calculatrice, le bouton rond choisit l\'inconnue. Saisis les nombres dans les autres champs : le résultat apparaît avec toutes les étapes.'),
  ('Nach jeder Variablen auflösen', 'Im Rechner wählt der runde Knopf die Unbekannte. Gib in den anderen Feldern Zahlen ein, und das Ergebnis erscheint mit allen Schritten.'),
  ('求解任意变量', '在计算器中,用圆形按钮选择未知量。在其他字段输入数值,结果会连同每一步一起显示。'))
S('formulas', ('See where it comes from', 'Open the Derivation tab to see how the formula follows from basic laws. The graph below shows how the result changes when you vary one input.'),
  ('Vidi odakle dolazi', 'Otvori karticu Derivation da vidiš kako formula sledi iz osnovnih zakona. Grafik ispod pokazuje kako se rezultat menja kad menjaš jednu veličinu.'),
  ('Mira de dónde viene', 'Abre la pestaña Derivation para ver cómo la fórmula sale de leyes básicas. La gráfica de abajo muestra cómo cambia el resultado al variar una entrada.'),
  ('Vois d\'où elle vient', 'Ouvre l\'onglet Derivation pour voir comment la formule découle des lois de base. Le graphique en dessous montre l\'effet d\'une seule variable.'),
  ('Sieh, woher sie kommt', 'Öffne den Reiter Derivation, um zu sehen, wie die Formel aus Grundgesetzen folgt. Das Diagramm darunter zeigt, wie sich das Ergebnis bei Änderung einer Größe verhält.'),
  ('了解来源', '打开“推导”标签,查看公式如何由基本定律得出。下方的图像显示改变某一输入时结果如何变化。'))

# ---------------------------------------------------------------- solver
S('solver', ('Type a problem', 'Write an equation, an inequality, a system separated by semicolons, or just an expression such as 6 + 4. Use ^ for powers.'),
  ('Ukucaj zadatak', 'Napiši jednačinu, nejednačinu, sistem razdvojen tačka-zarezom ili samo izraz poput 6 + 4. Za stepen koristi ^.'),
  ('Escribe un problema', 'Escribe una ecuación, una inecuación, un sistema separado por punto y coma o solo una expresión como 6 + 4. Usa ^ para potencias.'),
  ('Saisis un problème', 'Écris une équation, une inéquation, un système séparé par des points-virgules, ou simplement une expression comme 6 + 4. Utilise ^ pour les puissances.'),
  ('Aufgabe eingeben', 'Schreibe eine Gleichung, eine Ungleichung, ein System mit Semikolons oder einfach einen Ausdruck wie 6 + 4. Potenzen mit ^.'),
  ('输入问题', '写出方程、不等式、用分号分隔的方程组,或像 6 + 4 这样的表达式。幂用 ^ 表示。'))
S('solver', ('Read the steps', 'Every transformation is explained, then checked by substitution. If a problem is outside what the solver can do exactly, it says so instead of guessing.'),
  ('Čitaj korake', 'Svaka transformacija je objašnjena, pa proverena zamenom. Ako je zadatak van onoga što rešavač tačno ume, to i kaže umesto da pogađa.'),
  ('Lee los pasos', 'Cada transformación se explica y luego se comprueba por sustitución. Si un problema excede lo que el solucionador puede hacer con exactitud, lo dice en vez de adivinar.'),
  ('Lis les étapes', 'Chaque transformation est expliquée puis vérifiée par substitution. Si un problème dépasse ce que le solveur sait faire exactement, il le dit au lieu de deviner.'),
  ('Schritte lesen', 'Jede Umformung wird erklärt und dann durch Einsetzen geprüft. Geht eine Aufgabe über das exakt Lösbare hinaus, sagt der Löser das, statt zu raten.'),
  ('阅读步骤', '每一步变换都有说明,并通过代入检验。如果问题超出求解器能精确处理的范围,它会如实说明而不是猜测。'))
S('solver', ('Use the examples', 'The Examples menu loads typical problems: quadratics, systems, absolute values, inequalities. Inequalities also get a number line.'),
  ('Koristi primere', 'Meni Examples učitava tipične zadatke: kvadratne, sisteme, apsolutne vrednosti, nejednačine. Nejednačine dobijaju i brojevnu pravu.'),
  ('Usa los ejemplos', 'El menú Examples carga problemas típicos: cuadráticas, sistemas, valores absolutos, inecuaciones. Las inecuaciones también muestran una recta numérica.'),
  ('Utilise les exemples', 'Le menu Examples charge des problèmes types : équations du second degré, systèmes, valeurs absolues, inéquations. Les inéquations ont aussi une droite numérique.'),
  ('Beispiele nutzen', 'Das Menü Examples lädt typische Aufgaben: quadratische Gleichungen, Systeme, Beträge, Ungleichungen. Ungleichungen bekommen auch einen Zahlenstrahl.'),
  ('使用示例', '“示例”菜单可载入典型题目:二次方程、方程组、绝对值、不等式。不等式还会显示数轴。'))

# ---------------------------------------------------------------- grapher
S('grapher', ('Add a curve', 'Type a formula such as sin(x) or x^2 - 3. The + Add menu also offers parametric curves, polar curves, implicit relations, inequalities and vector fields.'),
  ('Dodaj krivu', 'Ukucaj formulu poput sin(x) ili x^2 - 3. Meni + Add nudi i parametarske, polarne, implicitne krive, nejednačine i vektorska polja.'),
  ('Añade una curva', 'Escribe una fórmula como sin(x) o x^2 - 3. El menú + Add ofrece también curvas paramétricas, polares, relaciones implícitas, inecuaciones y campos vectoriales.'),
  ('Ajoute une courbe', 'Tape une formule comme sin(x) ou x^2 - 3. Le menu + Add propose aussi courbes paramétriques, polaires, relations implicites, inéquations et champs de vecteurs.'),
  ('Kurve hinzufügen', 'Tippe eine Formel wie sin(x) oder x^2 - 3. Das Menü + Add bietet auch Parameter-, Polarkurven, implizite Relationen, Ungleichungen und Vektorfelder.'),
  ('添加曲线', '输入如 sin(x) 或 x^2 - 3 的公式。“+ 添加”菜单还提供参数曲线、极坐标曲线、隐式关系、不等式和向量场。'))
S('grapher', ('Use sliders', 'The letters a, b, c, d work as parameters in every formula. Move the sliders or press anim to watch the graph change.'),
  ('Koristi klizače', 'Slova a, b, c, d rade kao parametri u svakoj formuli. Pomeraj klizače ili pritisni anim da gledaš kako se grafik menja.'),
  ('Usa los deslizadores', 'Las letras a, b, c, d funcionan como parámetros en cualquier fórmula. Mueve los deslizadores o pulsa anim para ver cambiar la gráfica.'),
  ('Utilise les curseurs', 'Les lettres a, b, c, d sont des paramètres dans toute formule. Bouge les curseurs ou appuie sur anim pour voir le graphique changer.'),
  ('Regler benutzen', 'Die Buchstaben a, b, c, d sind in jeder Formel Parameter. Bewege die Regler oder drücke anim, um den Graphen sich verändern zu sehen.'),
  ('使用滑块', '字母 a、b、c、d 在每个公式中都是参数。移动滑块或点击“动画”,观察图像变化。'))
S('grapher', ('Move around', 'Drag or use W A S D / arrow keys to pan, wheel or Q E to zoom. Roots, extrema, intersections and asymptotes are marked automatically.'),
  ('Kreći se po grafiku', 'Prevuci ili koristi W A S D / strelice za pomeranje, točkić ili Q E za zum. Nule, ekstremi, preseci i asimptote označavaju se automatski.'),
  ('Muévete por la gráfica', 'Arrastra o usa W A S D / flechas para desplazarte, rueda o Q E para el zoom. Raíces, extremos, intersecciones y asíntotas se marcan solos.'),
  ('Déplace-toi', 'Glisse ou utilise W A S D / flèches pour te déplacer, molette ou Q E pour zoomer. Racines, extrema, intersections et asymptotes sont marqués automatiquement.'),
  ('Bewegen', 'Ziehen oder W A S D / Pfeiltasten zum Verschieben, Mausrad oder Q E zum Zoomen. Nullstellen, Extrema, Schnittpunkte und Asymptoten werden automatisch markiert.'),
  ('移动视图', '拖动或用 W A S D / 方向键平移,滚轮或 Q E 缩放。根、极值、交点和渐近线会自动标出。'))

# ---------------------------------------------------------------- vectors
S('vectors', ('Place vectors', 'Drag the round tip of a vector on the canvas, or type its numbers in the list. Press + Add vector for more.'),
  ('Postavi vektore', 'Prevuci okrugli vrh vektora na platnu ili upiši njegove brojeve u listi. Pritisni + Add vector za još.'),
  ('Coloca vectores', 'Arrastra la punta redonda de un vector en el lienzo o escribe sus números en la lista. Pulsa + Add vector para añadir más.'),
  ('Place des vecteurs', 'Fais glisser le bout rond d\'un vecteur sur le canevas ou saisis ses nombres dans la liste. Appuie sur + Add vector pour en ajouter.'),
  ('Vektoren setzen', 'Ziehe die runde Spitze eines Vektors auf der Fläche oder tippe seine Zahlen in die Liste. + Add vector fügt weitere hinzu.'),
  ('放置向量', '在画布上拖动向量末端的圆圈,或在列表中输入数值。点击“+ 添加向量”可添加更多。'))
S('vectors', ('Operate on them', 'Choose two vectors P and Q to see their dot product, cross product, angle, projection and the formulas with your numbers filled in.'),
  ('Radi sa njima', 'Izaberi dva vektora P i Q da vidiš skalarni i vektorski proizvod, ugao, projekciju i formule sa tvojim brojevima.'),
  ('Opera con ellos', 'Elige dos vectores P y Q para ver su producto escalar y vectorial, el ángulo, la proyección y las fórmulas con tus números.'),
  ('Calcule avec', 'Choisis deux vecteurs P et Q pour voir leur produit scalaire et vectoriel, l\'angle, la projection et les formules avec tes nombres.'),
  ('Damit rechnen', 'Wähle zwei Vektoren P und Q und sieh Skalar- und Kreuzprodukt, Winkel, Projektion und die Formeln mit deinen Zahlen.'),
  ('进行运算', '选择两个向量 P 和 Q,即可看到它们的点积、叉积、夹角、投影,以及代入你数值的公式。'))
S('vectors', ('Forces in equilibrium', 'Tick "Treat them as forces" to find the equilibrant, the force that balances the sum. A zero sum means the vectors are in equilibrium.'),
  ('Sile u ravnoteži', 'Čekiraj "Treat them as forces" da nađeš ekvilibrantu, silu koja uravnotežuje zbir. Nulti zbir znači da su vektori u ravnoteži.'),
  ('Fuerzas en equilibrio', 'Marca "Treat them as forces" para hallar la equilibrante, la fuerza que equilibra la suma. Una suma nula significa equilibrio.'),
  ('Forces en équilibre', 'Coche "Treat them as forces" pour trouver l\'équilibrante, la force qui équilibre la somme. Une somme nulle signifie équilibre.'),
  ('Kräfte im Gleichgewicht', 'Hake "Treat them as forces" an, um die Gleichgewichtskraft zu finden, die die Summe ausgleicht. Summe null heißt Gleichgewicht.'),
  ('平衡力', '勾选“视为力”可求出平衡力,即与合力相平衡的力。和为零表示这些向量处于平衡状态。'))

# ---------------------------------------------------------------- optics
S('optics', ('Add light and objects', 'Use Add light for rays, beams, fans and point sources, and Add object for mirrors, lenses, prisms, screens and glass balls. Rays follow Snell\'s law exactly.'),
  ('Dodaj svetlost i objekte', 'Add light daje zrake, snopove, lepeze i tačkaste izvore, a Add object ogledala, sočiva, prizme, ekrane i staklene lopte. Zraci tačno prate Snelov zakon.'),
  ('Añade luz y objetos', 'Add light ofrece rayos, haces, abanicos y fuentes puntuales; Add object espejos, lentes, prismas, pantallas y bolas de vidrio. Los rayos siguen exactamente la ley de Snell.'),
  ('Ajoute lumière et objets', 'Add light propose rayons, faisceaux, éventails et sources ponctuelles ; Add object miroirs, lentilles, prismes, écrans et boules de verre. Les rayons suivent exactement la loi de Snell.'),
  ('Licht und Objekte hinzufügen', 'Add light liefert Strahlen, Bündel, Fächer und Punktquellen, Add object Spiegel, Linsen, Prismen, Schirme und Glaskugeln. Die Strahlen folgen exakt dem Snelliusschen Gesetz.'),
  ('添加光源和物体', '“添加光源”提供光线、光束、扇形光线和点光源,“添加物体”提供镜子、透镜、棱镜、屏幕和玻璃球。光线严格遵循斯涅尔定律。'))
S('optics', ('Drag, rotate, edit', 'Drag an object to move it and the round handle to rotate it (Shift = 15 degree steps). Click it to edit focal length, refractive index and more in the panel.'),
  ('Prevuci, okreni, menjaj', 'Prevuci objekat da ga pomeriš, a okrugli ručkom ga rotiraš (Shift = koraci od 15 stepeni). Klikni ga da menjaš žižnu daljinu, indeks prelamanja i ostalo u panelu.'),
  ('Arrastra, gira, edita', 'Arrastra un objeto para moverlo y el tirador redondo para girarlo (Shift = pasos de 15 grados). Haz clic para editar distancia focal, índice de refracción y más en el panel.'),
  ('Glisse, tourne, modifie', 'Glisse un objet pour le déplacer et la poignée ronde pour le tourner (Maj = pas de 15 degrés). Clique dessus pour modifier distance focale, indice de réfraction, etc. dans le panneau.'),
  ('Ziehen, drehen, ändern', 'Ziehe ein Objekt zum Verschieben und den runden Griff zum Drehen (Umschalt = 15-Grad-Schritte). Klicke es an, um Brennweite, Brechzahl u. a. im Bereich zu ändern.'),
  ('拖动、旋转、编辑', '拖动物体可移动,拖动圆形手柄可旋转(Shift = 15 度步进)。点击物体后可在面板中修改焦距、折射率等。'))
S('optics', ('Try the examples', 'Examples loads a prism with white light, a telescope, a periscope, a concave mirror, a corner reflector and more. Mirror and lens modes with the lens equation are in the mode buttons.'),
  ('Probaj primere', 'Examples učitava prizmu sa belom svetlošću, teleskop, periskop, konkavno ogledalo, ugaoni reflektor i još. Režimi ogledala i sočiva sa jednačinom sočiva su u dugmadima režima.'),
  ('Prueba los ejemplos', 'Examples carga un prisma con luz blanca, un telescopio, un periscopio, un espejo cóncavo, un reflector de esquina y más. Los modos de espejo y lente con la ecuación de la lente están en los botones de modo.'),
  ('Essaie les exemples', 'Examples charge un prisme avec lumière blanche, un télescope, un périscope, un miroir concave, un réflecteur d\'angle, etc. Les modes miroir et lentille avec l\'équation des lentilles sont dans les boutons de mode.'),
  ('Beispiele ausprobieren', 'Examples lädt ein Prisma mit weißem Licht, ein Fernrohr, ein Periskop, einen Hohlspiegel, einen Tripelspiegel u. a. Spiegel- und Linsenmodi mit der Linsengleichung sind in den Modus-Knöpfen.'),
  ('试试示例', '“示例”可载入白光棱镜、望远镜、潜望镜、凹面镜、角反射器等。镜子和透镜模式(含透镜公式)在模式按钮中。'))

# ---------------------------------------------------------------- space
S('space', ('Choose a system', 'Pick a scene: the solar system, Jupiter and its moons, Pluto and Charon, Halley\'s comet, planets around a black hole, or an empty space.'),
  ('Izaberi sistem', 'Izaberi scenu: Sunčev sistem, Jupiter i njegovi meseci, Pluton i Haron, Halejeva kometa, planete oko crne rupe ili prazan prostor.'),
  ('Elige un sistema', 'Elige una escena: el sistema solar, Júpiter y sus lunas, Plutón y Caronte, el cometa Halley, planetas alrededor de un agujero negro o espacio vacío.'),
  ('Choisis un système', 'Choisis une scène : le système solaire, Jupiter et ses lunes, Pluton et Charon, la comète de Halley, des planètes autour d\'un trou noir ou l\'espace vide.'),
  ('System wählen', 'Wähle eine Szene: Sonnensystem, Jupiter und seine Monde, Pluto und Charon, Halleyscher Komet, Planeten um ein Schwarzes Loch oder leerer Raum.'),
  ('选择天体系统', '选择场景:太阳系、木星及其卫星、冥王星和卡戎、哈雷彗星、黑洞周围的行星,或空白的太空。'))
S('space', ('Place planets, moons and black holes', 'Choose a body type and click on the canvas. Tick "Place on a circular orbit around the selected body" and a click drops a planet or moon on a circular orbit; Place on orbit gives an ellipse.'),
  ('Postavi planete, mesece i crne rupe', 'Izaberi vrstu tela i klikni na platno. Čekiraj "Place on a circular orbit around the selected body" i klik spušta planetu ili mesec na kružnu orbitu; Place on orbit daje elipsu.'),
  ('Coloca planetas, lunas y agujeros negros', 'Elige un tipo de cuerpo y haz clic en el lienzo. Marca "Place on a circular orbit around the selected body" y un clic coloca un planeta o luna en órbita circular; Place on orbit da una elipse.'),
  ('Place planètes, lunes et trous noirs', 'Choisis un type de corps et clique sur le canevas. Coche "Place on a circular orbit around the selected body" et un clic pose une planète ou une lune sur une orbite circulaire ; Place on orbit donne une ellipse.'),
  ('Planeten, Monde und Schwarze Löcher setzen', 'Wähle einen Körpertyp und klicke auf die Fläche. Mit „Place on a circular orbit around the selected body“ setzt ein Klick einen Planeten oder Mond auf eine Kreisbahn; Place on orbit ergibt eine Ellipse.'),
  ('放置行星、卫星和黑洞', '选择天体类型并点击画布。勾选“放到环绕所选天体的圆轨道上”后,一次点击即可把行星或卫星放到圆轨道上;“放入轨道”可得到椭圆轨道。'))
S('space', ('Read the vectors', 'Red arrows are velocities, blue arrows are the gravitational force on each body. Select a body to see its Kepler orbit, period, periapsis and apoapsis in the panel.'),
  ('Čitaj vektore', 'Crvene strelice su brzine, plave gravitaciona sila na svako telo. Izaberi telo da vidiš njegovu Keplerovu orbitu, period, periaps i apoaps u panelu.'),
  ('Lee los vectores', 'Las flechas rojas son velocidades, las azules la fuerza gravitatoria sobre cada cuerpo. Selecciona un cuerpo para ver su órbita kepleriana, periodo, periapsis y apoapsis en el panel.'),
  ('Lis les vecteurs', 'Les flèches rouges sont les vitesses, les bleues la force gravitationnelle sur chaque corps. Sélectionne un corps pour voir son orbite képlérienne, sa période, son périapside et son apoapside.'),
  ('Vektoren lesen', 'Rote Pfeile sind Geschwindigkeiten, blaue die Gravitationskraft auf jeden Körper. Wähle einen Körper, um Kepler-Bahn, Umlaufzeit, Periapsis und Apoapsis im Bereich zu sehen.'),
  ('读懂向量', '红色箭头是速度,蓝色箭头是每个天体受到的引力。选中一个天体,即可在面板中看到它的开普勒轨道、周期、近心点和远心点。'))
S('space', ('Control time and view', 'Use the time-scale slider to run from minutes to years per second. Move with W A S D, zoom with the wheel or Q E, and switch to the spacetime view to see curvature.'),
  ('Upravljaj vremenom i pogledom', 'Klizačem razmere vremena ideš od minuta do godina u sekundi. Kreći se sa W A S D, zumiraj točkićem ili Q E, a pogled prostor-vremena pokazuje zakrivljenost.'),
  ('Controla el tiempo y la vista', 'El control de escala de tiempo va de minutos a años por segundo. Muévete con W A S D, haz zoom con la rueda o Q E, y cambia a la vista del espaciotiempo para ver la curvatura.'),
  ('Contrôle le temps et la vue', 'Le curseur d\'échelle de temps va de minutes à années par seconde. Déplace-toi avec W A S D, zoome à la molette ou Q E, et passe à la vue espace-temps pour voir la courbure.'),
  ('Zeit und Ansicht steuern', 'Der Zeitskala-Regler reicht von Minuten bis Jahren pro Sekunde. Bewege dich mit W A S D, zoome mit Mausrad oder Q E und wechsle zur Raumzeit-Ansicht, um die Krümmung zu sehen.'),
  ('控制时间和视图', '用时间比例滑块可从每秒几分钟调到每秒几年。用 W A S D 移动,滚轮或 Q E 缩放,切换到时空视图可看到曲率。'))

# ---------------------------------------------------------------- nuclear
S('nuclear', ('What this lab does', 'It has a free reactor sandbox, radioactive decay chains, and three classic modes: binding energy, nuclear reactions and a chain-reaction toy. Pick one with the buttons at the top of the left panel.'),
  ('Šta radi ova laboratorija', 'Ima slobodan sandbox reaktora, lance radioaktivnog raspada i tri klasična režima: energija vezivanja, nuklearne reakcije i igračka lančane reakcije. Biraš ih dugmadima na vrhu levog panela.'),
  ('Qué hace este laboratorio', 'Tiene un sandbox de reactor libre, cadenas de desintegración radiactiva y tres modos clásicos: energía de enlace, reacciones nucleares y un juguete de reacción en cadena. Elige con los botones arriba del panel izquierdo.'),
  ('Ce que fait ce labo', 'Il propose un sandbox de réacteur libre, des chaînes de désintégration radioactive et trois modes classiques : énergie de liaison, réactions nucléaires et un jouet de réaction en chaîne. Choisis avec les boutons en haut du panneau gauche.'),
  ('Was dieses Labor kann', 'Es hat eine freie Reaktor-Sandbox, radioaktive Zerfallsketten und drei klassische Modi: Bindungsenergie, Kernreaktionen und ein Kettenreaktions-Spielzeug. Wähle sie mit den Knöpfen oben im linken Bereich.'),
  ('本实验室的功能', '它包含自由的反应堆沙盒、放射性衰变链,以及三种经典模式:结合能、核反应和链式反应玩具。用左侧面板顶部的按钮选择。'))
S('nuclear', ('Paint a reactor', 'Choose a material (fuel, moderator, absorber) and drag on the canvas. Fuel splits when a neutron hits it, the moderator slows neutrons down so they split fuel more easily, and the absorber swallows them.'),
  ('Nacrtaj reaktor', 'Izaberi materijal (gorivo, moderator, apsorber) i vuci po platnu. Gorivo se cepa kad ga pogodi neutron, moderator usporava neutrone da lakše cepaju gorivo, a apsorber ih guta.'),
  ('Pinta un reactor', 'Elige un material (combustible, moderador, absorbente) y arrastra sobre el lienzo. El combustible se fisiona cuando lo golpea un neutrón, el moderador frena los neutrones para que fisionen mejor el combustible y el absorbente los engulle.'),
  ('Dessine un réacteur', 'Choisis un matériau (combustible, modérateur, absorbeur) et glisse sur le canevas. Le combustible fissionne quand un neutron le frappe, le modérateur ralentit les neutrons pour qu\'ils fissionnent mieux le combustible et l\'absorbeur les avale.'),
  ('Reaktor malen', 'Wähle ein Material (Brennstoff, Moderator, Absorber) und ziehe auf der Fläche. Brennstoff spaltet sich, wenn ihn ein Neutron trifft, der Moderator bremst Neutronen, damit sie leichter spalten, und der Absorber verschluckt sie.'),
  ('绘制反应堆', '选择材料(燃料、慢化剂、吸收体)并在画布上拖动。中子击中燃料时燃料发生裂变,慢化剂使中子减速以更容易引发裂变,吸收体则把中子吞掉。'))
S('nuclear', ('Read k', 'The simulation runs by itself and shows k, the number of new fissions caused by each fission. k above 1 means the chain reaction grows, k equal to 1 steady, below 1 it dies out. The Show buttons switch the picture between materials, fission and neutron flux.'),
  ('Čitaj k', 'Simulacija radi sama i prikazuje k, broj novih fisija koje izazove svaka fisija. k veće od 1 znači da lančana reakcija raste, jednako 1 da je stabilna, manje od 1 da se gasi. Dugmad Show menjaju sliku između materijala, fisije i fluksa neutrona.'),
  ('Lee k', 'La simulación corre sola y muestra k, las nuevas fisiones que causa cada fisión. k mayor que 1: la reacción en cadena crece; igual a 1: estable; menor que 1: se apaga. Los botones Show cambian la imagen entre materiales, fisión y flujo de neutrones.'),
  ('Lis k', 'La simulation tourne seule et affiche k, le nombre de nouvelles fissions causées par chaque fission. k supérieur à 1 : la réaction en chaîne croît ; égal à 1 : stable ; inférieur à 1 : elle s\'éteint. Les boutons Show changent l\'image entre matériaux, fission et flux de neutrons.'),
  ('k ablesen', 'Die Simulation läuft von selbst und zeigt k, die Zahl neuer Spaltungen pro Spaltung. k über 1: die Kettenreaktion wächst; gleich 1: stabil; unter 1: sie erlischt. Die Show-Knöpfe schalten das Bild zwischen Materialien, Spaltung und Neutronenfluss um.'),
  ('读懂 k', '模拟会自动运行并显示 k,即每次裂变引起的新裂变数。k 大于 1 链式反应增长,等于 1 稳定,小于 1 逐渐熄灭。“显示”按钮可在材料、裂变和中子通量之间切换。'))
S('nuclear', ('Start from an example', 'The Examples buttons build real reactor types: water reactor, graphite pile, heavy water, control rods, a source-driven assembly. Change one thing and watch k move.'),
  ('Kreni od primera', 'Dugmad Examples grade prave tipove reaktora: vodeni reaktor, grafitni stub, teška voda, kontrolne šipke, sklop sa izvorom. Promeni jednu stvar i gledaj kako se k pomera.'),
  ('Empieza con un ejemplo', 'Los botones Examples construyen tipos reales de reactor: de agua, pila de grafito, agua pesada, barras de control, un conjunto con fuente. Cambia una cosa y mira cómo se mueve k.'),
  ('Pars d\'un exemple', 'Les boutons Examples construisent de vrais types de réacteur : à eau, pile à graphite, eau lourde, barres de contrôle, assemblage avec source. Change une chose et regarde k bouger.'),
  ('Mit einem Beispiel beginnen', 'Die Examples-Knöpfe bauen echte Reaktortypen: Wasserreaktor, Graphitmeiler, Schwerwasser, Steuerstäbe, eine Anordnung mit Quelle. Ändere eine Sache und sieh k sich bewegen.'),
  ('从示例开始', '“示例”按钮会搭建真实的反应堆类型:水堆、石墨堆、重水堆、控制棒、带中子源的装置。改变一项设置,观察 k 的变化。'))
S('nuclear', ('Reactions and decay', 'Nuclear reactions shows real fission channels (not just barium and krypton), fusion and decay with the energy released from exact masses. Decay chains lets you speed time up from microseconds to billions of years.'),
  ('Reakcije i raspad', 'Nuclear reactions prikazuje prave kanale fisije (ne samo barijum i kripton), fuziju i raspad sa oslobođenom energijom iz tačnih masa. Decay chains ubrzava vreme od mikrosekundi do milijardi godina.'),
  ('Reacciones y desintegración', 'Nuclear reactions muestra canales reales de fisión (no solo bario y criptón), fusión y desintegración con la energía liberada a partir de masas exactas. Decay chains acelera el tiempo de microsegundos a miles de millones de años.'),
  ('Réactions et désintégration', 'Nuclear reactions montre de vrais canaux de fission (pas seulement baryum et krypton), fusion et désintégration avec l\'énergie libérée à partir de masses exactes. Decay chains accélère le temps de la microseconde à des milliards d\'années.'),
  ('Reaktionen und Zerfall', 'Nuclear reactions zeigt echte Spaltkanäle (nicht nur Barium und Krypton), Fusion und Zerfall mit der aus exakten Massen berechneten Energie. Decay chains beschleunigt die Zeit von Mikrosekunden bis zu Milliarden Jahren.'),
  ('反应与衰变', '“核反应”展示真实的裂变通道(不只是钡和氪)、聚变和衰变,并根据精确质量计算释放的能量。“衰变链”可把时间从微秒加速到数十亿年。'))

# ---------------------------------------------------------------- acoustics
S('acoustics', ('Make some sound', 'Pick a tool: add a sound source (continuous tone or a single clap) and a microphone anywhere in the room. The simulation shows real pressure waves in slow motion.'),
  ('Napravi zvuk', 'Izaberi alat: dodaj izvor zvuka (neprekidan ton ili jedan pljesak) i mikrofon bilo gde u sobi. Simulacija prikazuje prave talase pritiska usporeno.'),
  ('Haz un poco de sonido', 'Elige una herramienta: añade una fuente de sonido (tono continuo o una palmada) y un micrófono en cualquier parte de la sala. La simulación muestra ondas de presión reales en cámara lenta.'),
  ('Fais du son', 'Choisis un outil : ajoute une source sonore (son continu ou un seul claquement) et un microphone n\'importe où dans la pièce. La simulation montre de vraies ondes de pression au ralenti.'),
  ('Schall erzeugen', 'Wähle ein Werkzeug: füge eine Schallquelle (Dauerton oder ein Klatschen) und ein Mikrofon irgendwo im Raum hinzu. Die Simulation zeigt echte Druckwellen in Zeitlupe.'),
  ('制造声音', '选择工具:在房间任意位置添加声源(连续音调或一次拍手)和麦克风。模拟以慢动作显示真实的压力波。'))
S('acoustics', ('Shape the room', 'Draw rigid walls that reflect sound, foam that absorbs it, and paint regions of other gases (helium, carbon dioxide, hot air) where sound travels at a different speed.'),
  ('Oblikuj sobu', 'Crtaj čvrste zidove koji odbijaju zvuk, penu koja ga upija, i boji oblasti drugih gasova (helijum, ugljen-dioksid, vreli vazduh) gde zvuk ima drugu brzinu.'),
  ('Da forma a la sala', 'Dibuja paredes rígidas que reflejan el sonido, espuma que lo absorbe, y pinta zonas de otros gases (helio, dióxido de carbono, aire caliente) donde el sonido viaja a otra velocidad.'),
  ('Façonne la pièce', 'Dessine des murs rigides qui réfléchissent le son, de la mousse qui l\'absorbe, et peins des zones d\'autres gaz (hélium, dioxyde de carbone, air chaud) où le son va à une autre vitesse.'),
  ('Den Raum formen', 'Zeichne harte Wände, die Schall reflektieren, Schaumstoff, der ihn schluckt, und male Bereiche anderer Gase (Helium, Kohlendioxid, heiße Luft), in denen sich Schall anders schnell ausbreitet.'),
  ('塑造房间', '绘制反射声音的刚性墙壁、吸收声音的泡沫,并涂抹其他气体区域(氦、二氧化碳、热空气),声音在其中的传播速度不同。'))
S('acoustics', ('Listen to the waves', 'Microphone graphs show the signal at each point. Two sources make interference, a closed room makes standing waves and echoes, a gas lens bends sound like glass bends light.'),
  ('Slušaj talase', 'Grafici mikrofona pokazuju signal u svakoj tački. Dva izvora prave interferenciju, zatvorena soba stojeće talase i jeku, gasno sočivo savija zvuk kao staklo svetlost.'),
  ('Escucha las ondas', 'Las gráficas de micrófono muestran la señal en cada punto. Dos fuentes producen interferencia, una sala cerrada ondas estacionarias y ecos, una lente de gas curva el sonido como el vidrio la luz.'),
  ('Écoute les ondes', 'Les graphiques des microphones montrent le signal en chaque point. Deux sources font des interférences, une pièce fermée des ondes stationnaires et des échos, une lentille de gaz courbe le son comme le verre la lumière.'),
  ('Wellen hören', 'Mikrofon-Diagramme zeigen das Signal an jedem Punkt. Zwei Quellen erzeugen Interferenz, ein geschlossener Raum stehende Wellen und Echos, eine Gaslinse biegt Schall wie Glas Licht.'),
  ('聆听波动', '麦克风图表显示每个位置的信号。两个声源产生干涉,封闭房间产生驻波和回声,气体透镜让声音像玻璃折射光一样弯曲。'))
S('acoustics', ('Try the examples', 'Examples builds a room with echoes, a gas lens, a barrier with diffraction, a parabolic reflector, a whispering gallery and a resonator. Select a source or microphone with the Select tool to edit it.'),
  ('Probaj primere', 'Examples gradi sobu sa jekom, gasno sočivo, prepreku sa difrakcijom, parabolični reflektor, galeriju šapata i rezonator. Alatom Select izaberi izvor ili mikrofon da ga menjaš.'),
  ('Prueba los ejemplos', 'Examples construye una sala con ecos, una lente de gas, una barrera con difracción, un reflector parabólico, una galería de susurros y un resonador. Con la herramienta Select elige una fuente o micrófono para editarlo.'),
  ('Essaie les exemples', 'Examples construit une pièce avec échos, une lentille de gaz, une barrière avec diffraction, un réflecteur parabolique, une galerie des murmures et un résonateur. Avec l\'outil Select, choisis une source ou un microphone pour le modifier.'),
  ('Beispiele ausprobieren', 'Examples baut einen Raum mit Echos, eine Gaslinse, eine Barriere mit Beugung, einen Parabolspiegel, eine Flüstergalerie und einen Resonator. Mit dem Select-Werkzeug wählst du eine Quelle oder ein Mikrofon zum Bearbeiten.'),
  ('试试示例', '“示例”可搭建带回声的房间、气体透镜、有衍射的障碍物、抛物面反射器、回音壁和共鸣器。用“选择”工具选中声源或麦克风即可编辑。'))

# ---------------------------------------------------------------- quantum
S('quantum', ('Two ways to explore', 'The 2D sandbox lets you draw walls and fire wave packets. The classic modes (wave packet, stationary states, double slit, hydrogen atom) are in the mode buttons above.'),
  ('Dva načina istraživanja', '2D sandbox ti dozvoljava da crtaš zidove i ispaljuješ talasne pakete. Klasični režimi (talasni paket, stacionarna stanja, dvostruki prorez, atom vodonika) su u dugmadima režima.'),
  ('Dos formas de explorar', 'El sandbox 2D te deja dibujar paredes y lanzar paquetes de ondas. Los modos clásicos (paquete de ondas, estados estacionarios, doble rendija, átomo de hidrógeno) están en los botones de modo.'),
  ('Deux façons d\'explorer', 'Le sandbox 2D permet de dessiner des murs et de lancer des paquets d\'ondes. Les modes classiques (paquet d\'ondes, états stationnaires, double fente, atome d\'hydrogène) sont dans les boutons de mode.'),
  ('Zwei Wege zum Erkunden', 'In der 2D-Sandbox zeichnest du Wände und schießt Wellenpakete ab. Die klassischen Modi (Wellenpaket, stationäre Zustände, Doppelspalt, Wasserstoffatom) sind in den Modus-Knöpfen.'),
  ('两种探索方式', '二维沙盒可以绘制墙壁并发射波包。经典模式(波包、定态、双缝、氢原子)在上方的模式按钮中。'))
S('quantum', ('Draw and launch', 'Choose Draw wall, Add packet or Straight wall and drag on the canvas. For a packet, the drag direction and length set its momentum. Colour shows the phase of the wave function and brightness its probability.'),
  ('Crtaj i ispali', 'Izaberi Draw wall, Add packet ili Straight wall i vuci po platnu. Za paket, smer i dužina vučenja određuju impuls. Boja pokazuje fazu talasne funkcije, a svetlina verovatnoću.'),
  ('Dibuja y lanza', 'Elige Draw wall, Add packet o Straight wall y arrastra sobre el lienzo. En un paquete, la dirección y longitud del arrastre fijan su momento. El color muestra la fase de la función de onda y el brillo su probabilidad.'),
  ('Dessine et lance', 'Choisis Draw wall, Add packet ou Straight wall et glisse sur le canevas. Pour un paquet, la direction et la longueur du glissement fixent son impulsion. La couleur montre la phase de la fonction d\'onde et la luminosité sa probabilité.'),
  ('Zeichnen und abschießen', 'Wähle Draw wall, Add packet oder Straight wall und ziehe auf der Fläche. Bei einem Paket legen Richtung und Länge des Ziehens den Impuls fest. Die Farbe zeigt die Phase der Wellenfunktion, die Helligkeit die Wahrscheinlichkeit.'),
  ('绘制并发射', '选择“绘制墙壁”“添加波包”或“直墙”,在画布上拖动。对于波包,拖动的方向和长度决定其动量。颜色表示波函数的相位,亮度表示概率。'))
S('quantum', ('Measure it', 'The Detector tool measures: a click either finds the particle there (the wave collapses to that spot) or does not (the wave is reshaped around it). Quantum mechanics is probabilistic, so every run differs.'),
  ('Izmeri ga', 'Alat Detector meri: klik ili nađe česticu tu (talas se skuplja na to mesto) ili ne nađe (talas se preoblikuje oko nje). Kvantna mehanika je probabilistička, pa je svako izvođenje drugačije.'),
  ('Mídelo', 'La herramienta Detector mide: un clic encuentra la partícula allí (la onda colapsa a ese punto) o no (la onda se remodela a su alrededor). La mecánica cuántica es probabilística, así que cada ejecución difiere.'),
  ('Mesure-le', 'L\'outil Detector mesure : un clic trouve la particule à cet endroit (l\'onde s\'effondre en ce point) ou non (l\'onde est remodelée autour). La mécanique quantique est probabiliste, chaque essai diffère.'),
  ('Messen', 'Das Detektor-Werkzeug misst: Ein Klick findet das Teilchen dort (die Welle kollabiert an diese Stelle) oder nicht (die Welle wird umgeformt). Quantenmechanik ist probabilistisch, jeder Lauf ist anders.'),
  ('进行测量', '“探测器”工具用于测量:点击后要么在该处发现粒子(波函数坍缩到那里),要么没有(波函数被重塑)。量子力学是概率性的,所以每次运行都不同。'))
S('quantum', ('Try the scenes', 'Single slit, closed box, tunnelling barrier, lens, circular billiard, harmonic trap, a lattice of scatterers, a potential step, a stadium billiard and a head-on collision are one click away.'),
  ('Probaj scene', 'Jedan prorez, zatvorena kutija, tunelska barijera, sočivo, kružni bilijar, harmonijska zamka, rešetka rasejavača, potencijalna stepenica, bilijar stadion i čeoni sudar su jedan klik daleko.'),
  ('Prueba las escenas', 'Rendija simple, caja cerrada, barrera de túnel, lente, billar circular, trampa armónica, red de dispersores, escalón de potencial, billar estadio y colisión frontal están a un clic.'),
  ('Essaie les scènes', 'Fente simple, boîte fermée, barrière tunnel, lentille, billard circulaire, piège harmonique, réseau de diffuseurs, marche de potentiel, billard stade et collision frontale sont à un clic.'),
  ('Szenen ausprobieren', 'Einzelspalt, geschlossene Box, Tunnelbarriere, Linse, Kreisbillard, harmonische Falle, Streuergitter, Potentialstufe, Stadionbillard und Frontalzusammenstoß sind einen Klick entfernt.'),
  ('试试各个场景', '单缝、封闭箱、隧穿势垒、透镜、圆形台球、谐振势阱、散射体晶格、势阶、体育场台球和正面碰撞,一键即可载入。'))


# ---------------------------------------------------------------- electronics
S('electronics', ('Pick a part, click the board', 'Choose a battery, resistor, bulb or any other part and click on the board. Parts that touch snap together and connect by themselves; R rotates the part you are placing.'),
  ('Izaberi deo, klikni na tablu', 'Izaberi bateriju, otpornik, sijalicu ili bilo koji drugi deo i klikni na tablu. Delovi koji se dodiruju se sami spoje; R rotira deo koji postavljaš.'),
  ('Elige una pieza y haz clic', 'Elige una pila, resistencia, bombilla u otra pieza y haz clic en el tablero. Las piezas que se tocan se unen solas; R gira la pieza que colocas.'),
  ('Choisis un composant, clique', 'Choisis une pile, une résistance, une ampoule ou un autre composant et clique sur la planche. Les composants qui se touchent se connectent seuls ; R fait pivoter celui que tu poses.'),
  ('Bauteil wählen, aufs Brett klicken', 'Wähle Batterie, Widerstand, Lampe oder ein anderes Bauteil und klicke aufs Brett. Bauteile, die sich berühren, verbinden sich selbst; R dreht das Bauteil, das du setzt.'),
  ('选择元件并点击电路板', '选择电池、电阻、灯泡或其他元件,然后点击电路板。相互接触的元件会自动连接;R 键旋转正在放置的元件。'))
S('electronics', ('Wire it up', 'Drag from the dot of one part to the dot of another to draw a wire. An orange ring means that dot is not connected yet. Right-click a wire to remove it.'),
  ('Spoji žicama', 'Povuci od tačke jednog dela do tačke drugog da nacrtaš žicu. Narandžasti prsten znači da ta tačka još nije povezana. Desni klik na žicu je briše.'),
  ('Conéctalo con cables', 'Arrastra desde el punto de una pieza al de otra para dibujar un cable. Un anillo naranja indica que ese punto aún no está conectado. Clic derecho en un cable lo quita.'),
  ('Relie avec des fils', 'Glisse du point d\'un composant à celui d\'un autre pour tracer un fil. Un anneau orange indique que ce point n\'est pas encore relié. Clic droit sur un fil pour le retirer.'),
  ('Leitungen ziehen', 'Ziehe vom Punkt eines Bauteils zum Punkt eines anderen, um eine Leitung zu zeichnen. Ein oranger Ring bedeutet: dieser Punkt ist noch nicht verbunden. Rechtsklick entfernt eine Leitung.'),
  ('连线', '从一个元件的圆点拖到另一个元件的圆点即可画出导线。橙色圆环表示该点尚未连接。右键点击导线可删除。'))
S('electronics', ('Watch the current flow', 'The moving dots show the direction and size of the current. Every value is shown with a sensible prefix (mV, \u00b5A, k\u03a9). Click a switch to open or close it and click a part to change its value.'),
  ('Gledaj kako teče struja', 'Pokretne tačke pokazuju smer i jačinu struje. Svaka vrednost je prikazana sa pravim prefiksom (mV, \u00b5A, k\u03a9). Klikni prekidač da ga otvoriš ili zatvoriš, a klikni deo da mu promeniš vrednost.'),
  ('Mira cómo fluye la corriente', 'Los puntos en movimiento muestran la dirección y el tamaño de la corriente. Cada valor usa un prefijo adecuado (mV, \u00b5A, k\u03a9). Haz clic en un interruptor para abrirlo o cerrarlo y en una pieza para cambiar su valor.'),
  ('Regarde le courant circuler', 'Les points mobiles montrent le sens et l\'intensité du courant. Chaque valeur utilise un préfixe adapté (mV, \u00b5A, k\u03a9). Clique sur un interrupteur pour l\'ouvrir ou le fermer, sur un composant pour changer sa valeur.'),
  ('Den Stromfluss beobachten', 'Die wandernden Punkte zeigen Richtung und Stärke des Stroms. Jeder Wert wird mit passendem Präfix angezeigt (mV, \u00b5A, k\u03a9). Klicke einen Schalter zum Öffnen oder Schließen und ein Bauteil, um seinen Wert zu ändern.'),
  ('观察电流', '移动的圆点显示电流的方向和大小。每个数值都使用合适的前缀(mV、\u00b5A、k\u03a9)。点击开关可断开或闭合,点击元件可修改其数值。'))
S('electronics', ('Select, copy, undo', 'Shift+click or drag a box to select several parts, then Ctrl+C / V, Del or R. Ctrl+Z undoes. The Examples list builds a working circuit in one click.'),
  ('Biraj, kopiraj, poništi', 'Shift+klik ili okvir bira više delova, zatim Ctrl+C / V, Del ili R. Ctrl+Z poništava. Lista Examples jednim klikom gradi gotovo kolo.'),
  ('Selecciona, copia, deshaz', 'Shift+clic o un marco selecciona varias piezas; luego Ctrl+C / V, Supr o R. Ctrl+Z deshace. La lista Examples construye un circuito funcional con un clic.'),
  ('Sélectionne, copie, annule', 'Maj+clic ou un cadre sélectionne plusieurs composants ; puis Ctrl+C / V, Suppr ou R. Ctrl+Z annule. La liste Examples construit un circuit fonctionnel en un clic.'),
  ('Auswählen, kopieren, rückgängig', 'Umschalt+Klick oder ein Rahmen wählt mehrere Bauteile; dann Strg+C / V, Entf oder R. Strg+Z macht rückgängig. Die Liste Examples baut mit einem Klick eine funktionierende Schaltung.'),
  ('选择、复制、撤销', 'Shift+点击或框选可选多个元件,然后 Ctrl+C / V、Del 或 R。Ctrl+Z 撤销。“示例”列表一键搭出可运行的电路。'))

LANGS = ['en', 'sr', 'es', 'fr', 'de', 'zh']
rows = []
inc = []
for lab, steps in L.items():
    for i, st in enumerate(steps):
        for part, pk in ((0, 't'), (1, 'b')):
            key = 'tut.%s.%d.%s' % (lab, i + 1, pk)
            rows.append(key + '|' + '|'.join(st[l][part].replace('|', '/') for l in LANGS))
    inc.append('    {"%s", %d},' % (lab, len(steps)))
open(root + '/tools/tutorial.tsv', 'w', encoding='utf8').write('\n'.join(rows) + '\n')
open(root + '/src/gui/tutorial_data.inc', 'w', encoding='utf8').write('// generated by tools/gen_tutorial.py\n' + '\n'.join(inc) + '\n')
print(len(rows), 'strings;', sum(len(v) for v in L.values()), 'steps')
