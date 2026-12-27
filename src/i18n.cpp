#include "i18n.hpp"

#include <algorithm>
#include <array>
#include <iterator>

namespace tc {
namespace {

using Text = std::string_view;
constexpr int count = int(Language::Count);
constexpr const char* names[count] = {
    "English", "Deutsch", "Français", "Español", "Italiano", "Русский", "Українська"
};

struct Row { Text label[count]; };

// Keep rows in English key order. Columns follow the Language enum above.
// English, German, French, Spanish, Italian, Russian, Ukrainian.
constexpr Row rows[] = {
    {{"0 - 9", "0 - 9", "0 - 9", "0 - 9", "0 - 9", "0 - 9", "0 - 9"}},
    {{"Add or remove a unit", "Einheit an- oder abwählen", "Ajouter ou retirer une unité", "Añadir o quitar una unidad", "Aggiungi o rimuovi un’unità", "Изменить состав группы", "Змінити склад групи"}},
    {{"Ally", "Verbündeter", "Allié", "Aliado", "Alleato", "Союзник", "Союзник"}},
    {{"Are you sure?", "Bist du sicher?", "Confirmer ?", "¿Confirmar?", "Confermi?", "Вы уверены?", "Ви впевнені?"}},
    {{"Artillery", "Artillerie", "Artillerie", "Artillería", "Artiglieria", "Артиллерия", "Артилерія"}},
    {{"Attack", "Angriff", "Attaque", "Ataque", "Attacco", "Атака", "Атака"}},
    {{"Attack-move", "Angriffsmarsch", "Avancer et tirer", "Avanzar y atacar", "Avanza e attacca", "С боем", "З боєм"}},
    {{"Audio muted", "Ton aus", "Son coupé", "Sin sonido", "Audio disattivato", "Звук выключен", "Звук вимкнено"}},
    {{"Audio on", "Ton an", "Son activé", "Sonido activo", "Audio attivo", "Звук включён", "Звук увімкнено"}},
    {{"Autopilot", "Autopilot", "Pilote auto", "Piloto auto.", "Pilota auto", "Автопилот", "Автопілот"}},
    {{"Autopilot active", "Autopilot aktiv", "Pilote auto actif", "Piloto auto. activo", "Pilota auto attivo", "Автопилот включён", "Автопілот увімкнено"}},
    {{"B", "B", "B", "B", "B", "B", "B"}},
    {{"Back", "Zurück", "Retour", "Volver", "Indietro", "Назад", "Назад"}},
    {{"Back to battle", "Zurück ins Gefecht", "Retour au combat", "Volver al combate", "Torna in battaglia", "Вернуться в бой", "Повернутися в бій"}},
    {{"Barracks", "Kaserne", "Caserne", "Cuartel", "Caserma", "Казарма", "Казарма"}},
    {{"Base", "Basis", "Base", "Base", "Base", "База", "База"}},
    {{"Base destroyed", "Basis zerstört", "Base détruite", "Base destruida", "Base distrutta", "База уничтожена", "Базу знищено"}},
    {{"Base power", "Basisstrom", "Énergie de la base", "Energía de la base", "Energia della base", "Энергия базы", "Енергія бази"}},
    {{"Blueprint", "Bauplan", "Plan", "Plano", "Progetto", "Чертёж", "Креслення"}},
    {{"Brawler", "Brecher", "Pugiliste", "Luchador", "Lottatore", "Штурмовик", "Штурмовик"}},
    {{"Build", "Bauen", "Construire", "Construir", "Costruisci", "Построить", "Збудувати"}},
    {{"Build a radar", "Radar bauen", "Construisez un radar", "Construye un radar", "Costruisci un radar", "Постройте радар", "Збудуйте радар"}},
    {{"Build a radar to track enemies", "Baue ein Radar zur Feindortung", "Construisez un radar pour repérer les ennemis", "Construye un radar para detectar enemigos", "Costruisci un radar per rilevare i nemici", "Постройте радар для поиска врагов", "Збудуйте радар для виявлення ворогів"}},
    {{"Build close to your base and keep your power supply stable.", "Baue nahe der Basis und sichere die Stromversorgung.", "Construisez près de la base et maintenez une alimentation stable.", "Construye cerca de tu base y asegura el suministro de energía.", "Costruisci vicino alla base e mantieni stabile la rete elettrica.", "Стройте рядом с базой и следите за запасом энергии.", "Будуйте біля бази й стежте за запасом енергії."}},
    {{"Build here", "Hier bauen", "Construire ici", "Construir aquí", "Costruisci qui", "Строить здесь", "Будувати тут"}},
    {{"Build near your base", "Baue nahe der Basis", "Construisez près de la base", "Construye cerca de tu base", "Costruisci vicino alla base", "Стройте ближе к базе", "Будуйте ближче до бази"}},
    {{"Build on land", "An Land bauen", "Construisez à terre", "Construye en tierra", "Costruisci a terra", "Стройте на суше", "Будуйте на суші"}},
    {{"Build radius", "Bauradius", "Rayon de construction", "Radio de construcción", "Raggio di costruzione", "Радиус застройки", "Радіус забудови"}},
    {{"Build shipyards on the coast. Green markers show available sites.", "Baue Werften an der Küste. Grüne Markierungen zeigen freie Bauplätze.", "Construisez les chantiers navals sur la côte. Les repères verts indiquent les sites libres.", "Construye astilleros en la costa. Las marcas verdes indican dónde puedes construir.", "Costruisci i cantieri navali sulla costa. I segni verdi indicano gli spazi disponibili.", "Стройте верфи на берегу. Зелёные метки показывают подходящие места.", "Будуйте верфі на березі. Зелені позначки вказують на придатні місця."}},
    {{"Build time", "Bauzeit", "Durée", "Tiempo de obra", "Tempo di costruzione", "Время сборки", "Час збирання"}},
    {{"Cancel", "Abbrechen", "Annuler", "Cancelar", "Annulla", "Отмена", "Скасувати"}},
    {{"Cannon", "Kanone", "Canon", "Cañón", "Cannone", "Пушка", "Гармата"}},
    {{"Cannot save designs", "Speichern fehlgeschlagen", "Échec de l’enregistrement", "Error al guardar diseños", "Errore di salvataggio", "Не удалось сохранить проекты", "Не вдалося зберегти проєкти"}},
    {{"Capture", "Erobern", "Capturer", "Capturar", "Conquista", "Захват", "Захоплення"}},
    {{"Cargo", "Fracht", "Cargaison", "Carga", "Carico", "Груз", "Вантаж"}},
    {{"Center", "Zentrieren", "Centrer", "Centrar", "Centra", "В центр", "У центр"}},
    {{"Choose a destination", "Ziel wählen", "Choisissez la destination", "Elige un destino", "Scegli la destinazione", "Укажите цель движения", "Укажіть ціль руху"}},
    {{"Choose a site", "Bauplatz wählen", "Choisissez un site", "Elige un lugar", "Scegli un’area", "Выберите место", "Виберіть місце"}},
    {{"Choose a vehicle part", "Bauteil wählen", "Choisissez un composant", "Elige una pieza", "Scegli un componente", "Выберите модуль машины", "Виберіть модуль машини"}},
    {{"Choosing a map starts a new battle", "Die Kartenwahl startet ein neues Gefecht", "Le choix de la carte lance une nouvelle bataille", "Elegir un mapa inicia una nueva batalla", "La scelta della mappa avvia una nuova battaglia", "Выбор карты начнёт новый бой", "Вибір мапи розпочне новий бій"}},
    {{"Click to return", "Klicken, um zurückzukehren", "Cliquez pour revenir", "Haz clic para volver", "Fai clic per tornare", "Нажмите, чтобы вернуться", "Натисніть, щоб повернутися"}},
    {{"Command", "Befehl", "Ordre", "Orden", "Ordine", "Приказ", "Наказ"}},
    {{"Construction", "Bau", "Construction", "Construcción", "Costruzione", "Строительство", "Будівництво"}},
    {{"Construction complete", "Bau abgeschlossen", "Construction terminée", "Construcción terminada", "Costruzione ultimata", "Строительство завершено", "Будівництво завершено"}},
    {{"Contested", "Umkämpft", "Disputé", "En disputa", "Conteso", "Идёт бой", "Триває бій"}},
    {{"Control group", "Gruppe", "Groupe", "Grupo", "Gruppo", "Группа", "Група"}},
    {{"Controls", "Steuerung", "Commandes", "Controles", "Comandi", "Управление", "Керування"}},
    {{"Controls and language", "Steuerung und Sprache", "Commandes et langue", "Controles e idioma", "Comandi e lingua", "Управление и язык", "Керування та мова"}},
    {{"Copy", "Kopieren", "Copier", "Copiar", "Copia", "Копировать", "Копіювати"}},
    {{"Cost", "Kosten", "Coût", "Coste", "Costo", "Цена", "Ціна"}},
    {{"Credits", "Credits", "Crédits", "Créditos", "Crediti", "Кредиты", "Кредити"}},
    {{"Ctrl + 0 - 9", "Strg + 0 - 9", "Ctrl + 0 - 9", "Ctrl + 0 - 9", "Ctrl + 0 - 9", "Ctrl + 0 - 9", "Ctrl + 0 - 9"}},
    {{"Custom", "Eigener Entwurf", "Sur mesure", "Personalizado", "Su misura", "Свой проект", "Власний проєкт"}},
    {{"Damage", "Schaden", "Dégâts", "Daño", "Danni", "Урон", "Шкода"}},
    {{"Defeat", "Niederlage", "Défaite", "Derrota", "Sconfitta", "Поражение", "Поразка"}},
    {{"Defense", "Abwehr", "Défense", "Defensa", "Difesa", "Оборона", "Оборона"}},
    {{"Delete", "Löschen", "Supprimer", "Eliminar", "Elimina", "Удалить", "Видалити"}},
    {{"Deploy", "Aufstellen", "Déployer", "Desplegar", "Schiera", "Развернуть", "Розгорнути"}},
    {{"Derricks", "Bohrtürme", "Puits", "Torres de extracción", "Torri di estrazione", "Вышки", "Вежі"}},
    {{"Design a vehicle", "Fahrzeug entwerfen", "Créer un véhicule", "Diseñar vehículo", "Progetta un veicolo", "Создать машину", "Створити машину"}},
    {{"Design removed", "Entwurf gelöscht", "Modèle supprimé", "Diseño eliminado", "Modello eliminato", "Проект удалён", "Проєкт видалено"}},
    {{"Design saved", "Entwurf gespeichert", "Modèle enregistré", "Diseño guardado", "Modello salvato", "Проект сохранён", "Проєкт збережено"}},
    {{"Designs", "Entwürfe", "Modèles", "Diseños", "Modelli", "Проекты", "Проєкти"}},
    {{"Destroy all enemy headquarters.", "Zerstöre alle feindlichen Hauptquartiere.", "Détruisez tous les QG ennemis.", "Destruye todos los cuarteles generales enemigos.", "Distruggi tutti i quartieri generali nemici.", "Уничтожьте все вражеские штабы.", "Знищте всі ворожі штаби."}},
    {{"Destroy the enemy headquarters", "Zerstöre das feindliche Hauptquartier", "Détruisez le QG ennemi", "Destruye el cuartel general enemigo", "Distruggi il quartier generale nemico", "Уничтожьте вражеский штаб", "Знищте ворожий штаб"}},
    {{"Drag to rotate", "Zum Drehen ziehen", "Glissez pour tourner", "Arrastra para girar", "Trascina per ruotare", "Тяните, чтобы вращать", "Тягніть, щоб обертати"}},
    {{"Drill captured", "Bohrturm erobert", "Foreuse capturée", "Perforadora capturada", "Trivella conquistata", "Буровая захвачена", "Бурову захоплено"}},
    {{"Drill lost", "Bohrturm verloren", "Foreuse perdue", "Perforadora perdida", "Trivella persa", "Буровая потеряна", "Бурову втрачено"}},
    {{"Drill site", "Bohrstelle", "Site de forage", "Zona de perforación", "Sito di estrazione", "Буровая площадка", "Буровий майданчик"}},
    {{"Drills", "Bohrtürme", "Foreuses", "Perforadoras", "Trivelle", "Буровые", "Бурові"}},
    {{"Drive", "Antrieb", "Propulsion", "Tracción", "Trazione", "Ходовая", "Ходова"}},
    {{"Drive and hull", "Antrieb und Rumpf", "Propulsion et coque", "Tracción y casco", "Trazione e scafo", "Ходовая и корпус", "Ходова й корпус"}},
    {{"Edit", "Ändern", "Modifier", "Editar", "Modifica", "Изменить", "Змінити"}},
    {{"Enemy", "Feind", "Ennemi", "Enemigo", "Nemico", "Враг", "Ворог"}},
    {{"Engineer", "Pionier", "Ingénieur", "Ingeniero", "Geniere", "Инженер", "Інженер"}},
    {{"Enter", "Eingabe", "Entrée", "Intro", "Invio", "Ввод", "Ввід"}},
    {{"Esc", "Esc", "Échap", "Esc", "Esc", "Esc", "Esc"}},
    {{"F2", "F2", "F2", "F2", "F2", "F2", "F2"}},
    {{"F4", "F4", "F4", "F4", "F4", "F4", "F4"}},
    {{"F6", "F6", "F6", "F6", "F6", "F6", "F6"}},
    {{"Factory", "Fabrik", "Usine", "Fábrica", "Fabbrica", "Завод", "Завод"}},
    {{"Factory required", "Fabrik nötig", "Usine requise", "Se necesita una fábrica", "Serve la fabbrica", "Нужен завод", "Потрібен завод"}},
    {{"Flanker", "Flankierer", "Voltigeur", "Flanqueador", "Incursore", "Рейдер", "Рейдер"}},
    {{"Fleet", "Flotte", "Flotte", "Flota", "Flotta", "Флот", "Флот"}},
    {{"Full", "Voll", "Plein", "Lleno", "Pieno", "Заполнено", "Заповнено"}},
    {{"G", "G", "G", "G", "G", "G", "G"}},
    {{"Game over", "Spiel vorbei", "Fin de partie", "Fin de la partida", "Partita finita", "Игра окончена", "Гру завершено"}},
    {{"Group is empty", "Gruppe ist leer", "Groupe vide", "Grupo vacío", "Gruppo vuoto", "Группа пуста", "Група порожня"}},
    {{"Gunboat", "Kanonenboot", "Canonnière", "Cañonera", "Cannoniera", "Канонерка", "Канонерка"}},
    {{"Gunboats stay on water. Hovercraft can cross the shoreline.", "Kanonenboote bleiben im Wasser. Luftkissenfahrzeuge fahren auch an Land.", "Les canonnières restent sur l’eau. Les aéroglisseurs peuvent aussi circuler à terre.", "Las cañoneras solo navegan por agua. Los aerodeslizadores también circulan por tierra.", "Le cannoniere navigano solo in acqua. Gli hovercraft si muovono anche sulla terraferma.", "Канонерки ходят только по воде. Машины на воздушной подушке могут выходить на сушу.", "Канонерки ходять лише по воді. Машини на повітряній подушці можуть виїжджати на сушу."}},
    {{"HQ", "HQ", "QG", "CG", "QG", "Штаб", "Штаб"}},
    {{"Harvester", "Sammler", "Collecteur", "Recolector", "Raccoglitore", "Сборщик", "Збирач"}},
    {{"Headquarters", "Hauptquartier", "QG", "Cuartel general", "Quartier generale", "Штаб", "Штаб"}},
    {{"Health", "Zustand", "Santé", "Salud", "Salute", "Здоровье", "Здоров’я"}},
    {{"Heavy", "Schwer", "Lourd", "Pesado", "Pesante", "Тяжёлый", "Важкий"}},
    {{"Helicopter", "Helikopter", "Hélicoptère", "Helicóptero", "Elicottero", "Вертолёт", "Вертоліт"}},
    {{"Helipad", "Heliport", "Héliport", "Helipuerto", "Eliporto", "Вертодром", "Вертодром"}},
    {{"Hide HUD", "HUD ausblenden", "Masquer l’interface", "Ocultar interfaz", "Nascondi interfaccia", "Скрыть интерфейс", "Сховати інтерфейс"}},
    {{"Hold", "Halten", "Maintenir", "Mantener", "Tieni premuto", "Удерживать", "Утримувати"}},
    {{"Hold a drill for extra income", "Halte einen Bohrturm für mehr Einnahmen", "Gardez une foreuse pour gagner plus de crédits", "Controla una perforadora para ganar más créditos", "Controlla una trivella per aumentare le entrate", "Удерживайте буровую для дополнительного дохода", "Утримуйте бурову для додаткового доходу"}},
    {{"Hover", "Luftkissen", "Coussin d’air", "Flotación", "A cuscino", "На подушке", "На подушці"}},
    {{"Howitzer", "Haubitze", "Obusier", "Obús", "Obice", "Гаубица", "Гаубиця"}},
    {{"Hull", "Rumpf", "Coque", "Casco", "Scafo", "Корпус", "Корпус"}},
    {{"Idle", "Wartet", "En attente", "Inactivo", "In attesa", "Ожидание", "Очікування"}},
    {{"Income", "Einnahmen", "Revenus", "Ingresos", "Entrate", "Доход", "Дохід"}},
    {{"Insufficient credits", "Zu wenig Credits", "Crédits insuffisants", "Faltan créditos", "Crediti insufficienti", "Мало кредитов", "Бракує кредитів"}},
    {{"Invalid order", "Ungültiger Befehl", "Ordre invalide", "Orden no válida", "Ordine non valido", "Неверный приказ", "Хибний наказ"}},
    {{"Jungle Ruins", "Dschungelruinen", "Ruines de la jungle", "Ruinas selváticas", "Rovine nella giungla", "Руины в джунглях", "Руїни в джунглях"}},
    {{"Keep the launch channel clear", "Hafenausfahrt freihalten", "Dégagez le chenal de sortie", "Despeja el canal de salida", "Libera il canale di uscita", "Освободите выход из верфи", "Звільніть вихід із верфі"}},
    {{"Land and water", "Land und Wasser", "Terre et eau", "Tierra y agua", "Terra e acqua", "Суша и вода", "Суша й вода"}},
    {{"Land route only", "Nur an Land", "Sur terre uniquement", "Solo por tierra", "Solo su terra", "Только по суше", "Лише суходолом"}},
    {{"Language", "Sprache", "Langue", "Idioma", "Lingua", "Язык", "Мова"}},
    {{"Laser", "Laser", "Laser", "Láser", "Laser", "Лазер", "Лазер"}},
    {{"Left click / drag", "Linksklick / ziehen", "Clic gauche / glisser", "Clic izq. / arrastrar", "Clic sx / trascina", "ЛКМ / рамка", "ЛКМ / рамка"}},
    {{"Left click to place", "Linksklick zum Platzieren", "Clic gauche pour placer", "Clic izquierdo para colocar", "Clic sinistro per posizionare", "ЛКМ для размещения", "ЛКМ для розміщення"}},
    {{"Left weapon", "Waffe links", "Arme gauche", "Arma izquierda", "Arma sinistra", "Оружие слева", "Зброя ліворуч"}},
    {{"Legs", "Beine", "Pattes", "Patas", "Gambe", "Ноги", "Ноги"}},
    {{"Light", "Leicht", "Léger", "Ligero", "Leggero", "Лёгкий", "Легкий"}},
    {{"Low power", "Strommangel", "Énergie faible", "Falta energía", "Poca energia", "Мало энергии", "Мало енергії"}},
    {{"M", "M", "M", "M", "M", "M", "M"}},
    {{"MG turret", "MG-Turm", "Mitrailleuse", "Ametralladora", "Mitragliatrice", "Пулемёт", "Кулемет"}},
    {{"Machine gun turret", "MG-Turm", "Tourelle à mitrailleuse", "Torreta de ametralladora", "Torretta mitragliatrice", "Пулемётная турель", "Кулеметна турель"}},
    {{"Manual control", "Manuelle Steuerung", "Contrôle manuel", "Control manual", "Controllo manuale", "Ручное управление", "Ручне керування"}},
    {{"Marksman", "Schütze", "Tireur d’élite", "Tirador", "Cecchino", "Снайпер", "Снайпер"}},
    {{"Mine minerals and capture drills for extra income.", "Baue Mineralien ab und erobere Bohrtürme für mehr Einnahmen.", "Extrayez des minerais et capturez des foreuses pour gagner plus de crédits.", "Extrae minerales y captura perforadoras para aumentar tus ingresos.", "Estrai minerali e conquista trivelle per aumentare le entrate.", "Добывайте минералы и захватывайте буровые для дополнительного дохода.", "Видобувайте мінерали й захоплюйте бурові для додаткового доходу."}},
    {{"Mineral field", "Mineralfeld", "Gisement", "Yacimiento", "Giacimento", "Месторождение", "Родовище"}},
    {{"Mineral supply", "Mineralvorrat", "Réserve de minerais", "Reserva de minerales", "Scorta di minerali", "Запас минералов", "Запас мінералів"}},
    {{"Minerals", "Mineralien", "Minerais", "Minerales", "Minerali", "Минералы", "Мінерали"}},
    {{"Missile battery", "Raketenbatterie", "Batterie de missiles", "Batería de misiles", "Batteria missili", "Ракетная батарея", "Ракетна батарея"}},
    {{"Missiles", "Raketen", "Missiles", "Misiles", "Missili", "Ракеты", "Ракети"}},
    {{"Move, mine, repair or attack", "Bewegen, abbauen, reparieren, angreifen", "Se déplacer, extraire, réparer ou attaquer", "Mover, extraer, reparar o atacar", "Muovi, estrai, ripara o attacca", "Идти, добывать, чинить или атаковать", "Рух, видобуток, ремонт або атака"}},
    {{"Mute", "Stummschalten", "Couper le son", "Silenciar", "Disattiva audio", "Выключить звук", "Вимкнути звук"}},
    {{"Name", "Name", "Nom", "Nombre", "Nome", "Название", "Назва"}},
    {{"Name your design", "Entwurf benennen", "Nommez votre modèle", "Nombra tu diseño", "Dai un nome al modello", "Назовите проект", "Назвіть проєкт"}},
    {{"Neutral", "Neutral", "Neutre", "Neutral", "Neutrale", "Нейтрально", "Нейтрально"}},
    {{"New battle", "Neues Gefecht", "Nouvelle bataille", "Nueva batalla", "Nuova battaglia", "Новый бой", "Новий бій"}},
    {{"New blueprint", "Neuer Bauplan", "Nouveau plan", "Nuevo plano", "Nuovo progetto", "Новый чертёж", "Нове креслення"}},
    {{"New design", "Neuer Entwurf", "Nouveau modèle", "Nuevo diseño", "Nuovo modello", "Новый проект", "Новий проєкт"}},
    {{"Next", "Weiter", "Suivant", "Siguiente", "Avanti", "Далее", "Далі"}},
    {{"No orders", "Keine Befehle", "Aucun ordre", "Sin órdenes", "Nessun ordine", "Нет приказов", "Немає наказів"}},
    {{"No power", "Kein Strom", "Sans énergie", "Sin energía", "Senza energia", "Нет питания", "Немає живлення"}},
    {{"No route", "Kein Weg", "Aucun itinéraire", "Sin ruta", "Percorso impossibile", "Путь не найден", "Шлях не знайдено"}},
    {{"No saved designs", "Keine Entwürfe", "Aucun modèle enregistré", "Sin diseños guardados", "Nessun modello salvato", "Нет сохранённых проектов", "Немає збережених проєктів"}},
    {{"Offline", "Inaktiv", "Hors ligne", "Sin conexión", "Inattivo", "Отключено", "Вимкнено"}},
    {{"Online", "Aktiv", "En ligne", "En línea", "Attivo", "В сети", "У мережі"}},
    {{"Open workshop", "Werkstatt öffnen", "Ouvrir l’atelier", "Abrir taller", "Apri officina", "Открыть мастерскую", "Відкрити майстерню"}},
    {{"Order a harvester from a refinery to collect minerals.", "Bestelle einen Sammler in der Raffinerie, um Mineralien abzubauen.", "Commandez un collecteur à la raffinerie pour extraire des minerais.", "Encarga un recolector en la refinería para extraer minerales.", "Ordina un raccoglitore alla raffineria per estrarre minerali.", "Закажите сборщик на комбинате для добычи минералов.", "Замовте збирач на комбінаті для видобутку мінералів."}},
    {{"Order canceled", "Befehl abgebrochen", "Ordre annulé", "Orden cancelada", "Ordine annullato", "Приказ отменён", "Наказ скасовано"}},
    {{"Outside map", "Außerhalb der Karte", "Hors de la carte", "Fuera del mapa", "Fuori mappa", "За пределами карты", "За межами мапи"}},
    {{"Page", "Seite", "Page", "Página", "Pagina", "Страница", "Сторінка"}},
    {{"Pan the camera", "Kamera bewegen", "Déplacer la caméra", "Mover cámara", "Sposta visuale", "Двигать камеру", "Рухати камеру"}},
    {{"Pause", "Pause", "Pause", "Pausa", "Pausa", "Пауза", "Пауза"}},
    {{"Paused", "Pausiert", "En pause", "En pausa", "In pausa", "Игра на паузе", "Гра на паузі"}},
    {{"Pier 07", "Pier 07", "Quai 07", "Muelle 07", "Molo 07", "Причал 07", "Причал 07"}},
    {{"Place on the shoreline", "Am Ufer platzieren", "Placez sur le rivage", "Coloca en la orilla", "Posiziona sulla riva", "Разместите на берегу", "Розмістіть на березі"}},
    {{"Polar Station", "Polarstation", "Station polaire", "Estación polar", "Stazione polare", "Полярная станция", "Полярна станція"}},
    {{"Power", "Strom", "Énergie", "Energía", "Energia", "Энергия", "Енергія"}},
    {{"Power output", "Stromerzeugung", "Puissance produite", "Energía producida", "Energia prodotta", "Выработка", "Виробіток"}},
    {{"Power plant", "Kraftwerk", "Centrale", "Central eléctrica", "Centrale", "Электростанция", "Електростанція"}},
    {{"Power restored", "Strom wieder da", "Énergie rétablie", "Energía restablecida", "Energia ripristinata", "Питание восстановлено", "Живлення відновлено"}},
    {{"Press Tab to take command", "Drücke Tab, um zu übernehmen", "Appuyez sur Tab pour prendre le contrôle", "Pulsa Tab para tomar el mando", "Premi Tab per prendere il comando", "Нажмите Tab, чтобы принять командование", "Натисніть Tab, щоб перебрати командування"}},
    {{"Previous", "Zurück", "Précédent", "Anterior", "Precedente", "Назад", "Назад"}},
    {{"Production", "Produktion", "Production", "Producción", "Produzione", "Производство", "Виробництво"}},
    {{"Q / E", "Q / E", "Q / E", "Q / E", "Q / E", "Q / E", "Q / E"}},
    {{"Queue", "Aufträge", "File", "Cola", "Coda", "Очередь", "Черга"}},
    {{"Queue empty", "Keine Aufträge", "File vide", "Cola vacía", "Coda vuota", "Очередь пуста", "Черга порожня"}},
    {{"Queued", "Vorgemerkt", "En attente", "En cola", "In coda", "В очереди", "У черзі"}},
    {{"Quit game", "Spiel beenden", "Quitter le jeu", "Salir del juego", "Esci dal gioco", "Выйти из игры", "Вийти з гри"}},
    {{"Radar", "Radar", "Radar", "Radar", "Radar", "Радар", "Радар"}},
    {{"Radar offline", "Radar inaktiv", "Radar hors ligne", "Radar inactivo", "Radar inattivo", "Радар отключён", "Радар вимкнено"}},
    {{"Range", "Reichweite", "Portée", "Alcance", "Gittata", "Дальность", "Дальність"}},
    {{"Ready", "Bereit", "Prêt", "Listo", "Pronto", "Готово", "Готово"}},
    {{"Ready to build", "Baubereit", "Prêt à construire", "Listo para construir", "Pronto a costruire", "Можно строить", "Можна будувати"}},
    {{"Ready to deploy", "Einsatzbereit", "Prêt au déploiement", "Listo para desplegar", "Pronto al dispiegamento", "Можно разместить", "Можна розмістити"}},
    {{"Recall a group", "Gruppe auswählen", "Rappeler un groupe", "Recuperar grupo", "Richiama gruppo", "Выбрать группу", "Вибрати групу"}},
    {{"Red Canyon", "Roter Canyon", "Canyon rouge", "Cañón Rojo", "Canyon rosso", "Красный каньон", "Червоний каньйон"}},
    {{"Refinery", "Raffinerie", "Raffinerie", "Refinería", "Raffineria", "Комбинат", "Комбінат"}},
    {{"Reinforcement deployed", "Verstärkung eingetroffen", "Renfort déployé", "Refuerzo desplegado", "Rinforzo schierato", "Прибыло подкрепление", "Прибуло підкріплення"}},
    {{"Remove design", "Entwurf löschen", "Supprimer le modèle", "Eliminar diseño", "Elimina modello", "Удалить проект", "Видалити проєкт"}},
    {{"Repair", "Reparieren", "Réparer", "Reparar", "Ripara", "Ремонт", "Ремонт"}},
    {{"Repair bay", "Werkstatt", "Réparation", "Taller", "Riparazioni", "Рембаза", "Рембаза"}},
    {{"Repair buildings", "Gebäude reparieren", "Réparer les bâtiments", "Reparar edificios", "Ripara edifici", "Ремонт зданий", "Ремонт будівель"}},
    {{"Repair pad", "Reparaturplatz", "Aire de réparation", "Zona de reparación", "Centro riparazioni", "Рембаза", "Рембаза"}},
    {{"Replace", "Ersetzen", "Remplacer", "Sustituir", "Sostituisci", "Заменить", "Замінити"}},
    {{"Requires barracks", "Kaserne nötig", "Caserne requise", "Requiere cuartel", "Serve la caserma", "Нужна казарма", "Потрібна казарма"}},
    {{"Requires factory", "Fabrik nötig", "Usine requise", "Requiere fábrica", "Serve la fabbrica", "Нужен завод", "Потрібен завод"}},
    {{"Requires helipad", "Heliport nötig", "Héliport requis", "Requiere helipuerto", "Serve l’eliporto", "Нужна вертолётная площадка", "Потрібен вертолітний майданчик"}},
    {{"Requires refinery", "Raffinerie nötig", "Raffinerie requise", "Requiere refinería", "Serve la raffineria", "Нужен комбинат", "Потрібен комбінат"}},
    {{"Requires shipyard", "Werft nötig", "Chantier naval requis", "Requiere astillero", "Serve il cantiere navale", "Нужна верфь", "Потрібна верф"}},
    {{"Restart", "Neustart", "Recommencer", "Reiniciar", "Ricomincia", "Заново", "Спочатку"}},
    {{"Resume", "Fortsetzen", "Reprendre", "Continuar", "Riprendi", "Продолжить", "Продовжити"}},
    {{"Rifleman", "Infanterist", "Fusilier", "Fusilero", "Fuciliere", "Стрелок", "Стрілець"}},
    {{"Right click", "Rechtsklick", "Clic droit", "Clic derecho", "Clic destro", "ПКМ", "ПКМ"}},
    {{"Right weapon", "Waffe rechts", "Arme droite", "Arma derecha", "Arma destra", "Оружие справа", "Зброя праворуч"}},
    {{"Right-click a damaged building with an engineer to repair it.", "Wähle einen Pionier und klicke zum Reparieren mit rechts auf ein beschädigtes Gebäude.", "Sélectionnez un ingénieur et faites un clic droit sur un bâtiment endommagé pour le réparer.", "Selecciona un ingeniero y haz clic derecho en un edificio dañado para repararlo.", "Seleziona un geniere e fai clic destro su un edificio danneggiato per ripararlo.", "Для ремонта выберите инженера и нажмите ПКМ по повреждённому зданию.", "Для ремонту виберіть інженера й натисніть ПКМ на пошкодженій будівлі."}},
    {{"Right-click a field with a harvester or a damaged building with an engineer.", "Rechtsklick mit einem Sammler auf ein Mineralfeld oder mit einem Pionier auf ein beschädigtes Gebäude.", "Clic droit sur un gisement avec un collecteur ou sur un bâtiment endommagé avec un ingénieur.", "Haz clic derecho en un yacimiento con un recolector o en un edificio dañado con un ingeniero.", "Con un raccoglitore fai clic destro su un giacimento, con un geniere su un edificio danneggiato.", "Выберите сборщик и нажмите ПКМ по месторождению или инженера и нажмите ПКМ по повреждённому зданию.", "Виберіть збирач і натисніть ПКМ на родовищі або інженера й натисніть ПКМ на пошкодженій будівлі."}},
    {{"Right-click to cancel", "Rechtsklick zum Abbrechen", "Clic droit pour annuler", "Clic derecho para cancelar", "Clic destro per annullare", "ПКМ для отмены", "ПКМ для скасування"}},
    {{"Right-click to deploy", "Rechtsklick zum Aufstellen", "Clic droit pour déployer", "Clic derecho para desplegar", "Clic destro per schierare", "ПКМ для размещения", "ПКМ для розміщення"}},
    {{"Rocketeer", "Raketenschütze", "Lance-roquettes", "Cohetero", "Lanciarazzi", "Ракетчик", "Ракетник"}},
    {{"Rockets", "Raketen", "Roquettes", "Cohetes", "Razzi", "Ракеты", "Ракети"}},
    {{"Roof weapon", "Dachwaffe", "Arme de toit", "Arma superior", "Arma superiore", "Оружие сверху", "Зброя згори"}},
    {{"Rotary gun", "Gatling", "Canon rotatif", "Cañón rotativo", "Cannone rotante", "Многостволка", "Багатоствольна гармата"}},
    {{"Sahara", "Sahara", "Sahara", "Sáhara", "Sahara", "Сахара", "Сахара"}},
    {{"Save", "Speichern", "Enregistrer", "Guardar", "Salva", "Сохранить", "Зберегти"}},
    {{"Save a group", "Gruppe speichern", "Affecter un groupe", "Guardar grupo", "Salva gruppo", "Запомнить группу", "Зберегти групу"}},
    {{"Save as new", "Als neu speichern", "Enregistrer une copie", "Guardar como nuevo", "Salva come nuovo", "Сохранить копию", "Зберегти копію"}},
    {{"Save blueprint", "Bauplan speichern", "Enregistrer le plan", "Guardar plano", "Salva progetto", "Сохранить чертёж", "Зберегти креслення"}},
    {{"Save changes", "Änderungen speichern", "Enregistrer les modifications", "Guardar cambios", "Salva modifiche", "Сохранить изменения", "Зберегти зміни"}},
    {{"Save screenshot", "Screenshot speichern", "Enregistrer une capture", "Guardar captura", "Salva schermata", "Снимок экрана", "Знімок екрана"}},
    {{"Saved", "Gespeichert", "Enregistré", "Guardado", "Salvato", "Сохранено", "Збережено"}},
    {{"Saved designs", "Gespeicherte Entwürfe", "Modèles enregistrés", "Diseños guardados", "Modelli salvati", "Сохранённые проекты", "Збережені проєкти"}},
    {{"Scout heli", "Spähheli", "Hélico", "Helicóptero", "Elicottero", "Вертолёт", "Вертоліт"}},
    {{"Scout helicopter", "Spähhelikopter", "Hélico de reconnaissance", "Helicóptero explorador", "Elicottero da ricognizione", "Вертолёт-разведчик", "Вертоліт-розвідник"}},
    {{"Screenshot saved", "Screenshot gespeichert", "Capture enregistrée", "Captura guardada", "Schermata salvata", "Снимок сохранён", "Знімок збережено"}},
    {{"Seconds", "Sekunden", "Secondes", "Segundos", "Secondi", "Секунды", "Секунди"}},
    {{"Select a battlefield", "Schlachtfeld wählen", "Choisissez le champ de bataille", "Elige un campo de batalla", "Scegli il campo di battaglia", "Выберите поле боя", "Виберіть поле бою"}},
    {{"Select a building from the sidebar, then click a valid site.", "Wähle ein Gebäude in der Seitenleiste und klicke auf einen freien Bauplatz.", "Choisissez un bâtiment dans le volet latéral, puis cliquez sur un site valide.", "Elige un edificio en el panel lateral y haz clic en un lugar válido.", "Scegli un edificio nel pannello laterale, poi fai clic su un’area valida.", "Выберите здание на боковой панели и нажмите на подходящую площадку.", "Виберіть будівлю на бічній панелі й натисніть на придатний майданчик."}},
    {{"Select a building, then click a valid site.", "Wähle ein Gebäude und klicke auf einen freien Bauplatz.", "Choisissez un bâtiment, puis cliquez sur un site valide.", "Elige un edificio y haz clic en un lugar válido.", "Scegli un edificio e fai clic su un’area valida.", "Выберите здание и нажмите на подходящую площадку.", "Виберіть будівлю й натисніть на придатний майданчик."}},
    {{"Select a design to produce it. Open the workshop to change parts.", "Wähle einen Entwurf für die Produktion. Ändere Bauteile in der Werkstatt.", "Choisissez un modèle à produire. Ouvrez l’atelier pour changer les pièces.", "Elige un diseño para producirlo. Abre el taller para cambiar piezas.", "Scegli un modello da produrre. Apri l’officina per cambiare i componenti.", "Выберите проект для производства. Меняйте модули в мастерской.", "Виберіть проєкт для виробництва. Змінюйте модулі в майстерні."}},
    {{"Select a unit first", "Erst eine Einheit wählen", "Sélectionnez une unité", "Selecciona una unidad", "Seleziona un’unità", "Сначала выберите бойца", "Спершу виберіть бійця"}},
    {{"Select all", "Alle wählen", "Tout choisir", "Elegir todo", "Seleziona tutto", "Выбрать всех", "Вибрати всіх"}},
    {{"Select map", "Karte wählen", "Choisir la carte", "Elegir mapa", "Scegli mappa", "Выбор карты", "Вибір мапи"}},
    {{"Select units", "Einheiten wählen", "Choisir les unités", "Elegir unidades", "Seleziona unità", "Выбрать войска", "Вибрати війська"}},
    {{"Selected", "Auswahl", "Sélection", "Selección", "Selezione", "Выбрано", "Вибрано"}},
    {{"Sensor range", "Sensorreichweite", "Portée du capteur", "Alcance del sensor", "Portata sensori", "Радиус обзора", "Радіус огляду"}},
    {{"Shift + LMB", "Shift + Linksklick", "Maj + clic gauche", "Mayús + clic izq.", "Maiusc + clic sx", "Shift + ЛКМ", "Shift + ЛКМ"}},
    {{"Shift + RMB", "Shift + Rechtsklick", "Maj + clic droit", "Mayús + clic der.", "Maiusc + clic dx", "Shift + ПКМ", "Shift + ПКМ"}},
    {{"Shipyard", "Werft", "Chantier naval", "Astillero", "Cantiere navale", "Верфь", "Верф"}},
    {{"Signal", "Signal", "Signal", "Señal", "Segnale", "Сигнал", "Сигнал"}},
    {{"Silo", "Silo", "Silo", "Silo", "Silo", "Хранилище", "Сховище"}},
    {{"Site blocked", "Bauplatz belegt", "Site bloqué", "Zona bloqueada", "Area occupata", "Место занято", "Місце зайняте"}},
    {{"Skirmish", "Gefecht", "Escarmouche", "Escaramuza", "Schermaglia", "Схватка", "Сутичка"}},
    {{"Space", "Leertaste", "Espace", "Espacio", "Spazio", "Пробел", "Пробіл"}},
    {{"Speed", "Tempo", "Vitesse", "Velocidad", "Velocità", "Скорость", "Швидкість"}},
    {{"Start", "Start", "Démarrer", "Iniciar", "Avvia", "Старт", "Старт"}},
    {{"Start battle", "Gefecht starten", "Lancer la bataille", "Iniciar batalla", "Avvia battaglia", "Начать бой", "Почати бій"}},
    {{"Stop", "Stopp", "Arrêt", "Detener", "Ferma", "Стоп", "Стоп"}},
    {{"Storage", "Lager", "Stockage", "Almacén", "Deposito", "Склад", "Склад"}},
    {{"Tab", "Tab", "Tab", "Tab", "Tab", "Tab", "Tab"}},
    {{"Tab to take command", "Mit Tab übernehmen", "Tab pour prendre le contrôle", "Tab para tomar el mando", "Tab per prendere il comando", "Tab — принять командование", "Tab — перебрати командування"}},
    {{"Take command", "Übernehmen", "Prendre le contrôle", "Tomar el mando", "Prendi il comando", "Принять командование", "Перебрати командування"}},
    {{"Time", "Zeit", "Temps", "Tiempo", "Tempo", "Время", "Час"}},
    {{"Titan Command", "Titan Command", "Titan Command", "Titan Command", "Titan Command", "Titan Command", "Titan Command"}},
    {{"Toggle radar view", "Radar umschalten", "Basculer le radar", "Alternar radar", "Cambia vista radar", "Переключить радар", "Перемкнути радар"}},
    {{"Tracks", "Ketten", "Chenilles", "Orugas", "Cingoli", "Гусеницы", "Гусениці"}},
    {{"Train units", "Einheiten ausbilden", "Former des unités", "Entrenar unidades", "Addestra unità", "Обучить бойцов", "Навчити бійців"}},
    {{"Turret", "Geschützturm", "Tourelle", "Torreta", "Torretta", "Турель", "Турель"}},
    {{"Unit", "Einheit", "Unité", "Unidad", "Unità", "Боец", "Боєць"}},
    {{"Unit orders", "Einheitenbefehle", "Ordres", "Órdenes", "Ordini", "Приказы", "Накази"}},
    {{"Units", "Einheiten", "Unités", "Unidades", "Unità", "Войска", "Війська"}},
    {{"Units ready", "Einheiten bereit", "Unités prêtes", "Unidades listas", "Unità pronte", "Войска готовы", "Війська готові"}},
    {{"Unknown", "Unbekannt", "Inconnu", "Desconocido", "Ignoto", "Неизвестно", "Невідомо"}},
    {{"Victory", "Sieg", "Victoire", "Victoria", "Vittoria", "Победа", "Перемога"}},
    {{"WASD", "WASD", "WASD", "WASD", "WASD", "WASD", "WASD"}},
    {{"Waiting for clear water", "Warte auf freie Ausfahrt", "En attente de sortie", "Esperando vía libre", "In attesa di via libera", "Выход из верфи занят", "Вихід із верфі зайнятий"}},
    {{"Watch demo", "Demo ansehen", "Voir la démo", "Ver demo", "Guarda la demo", "Смотреть демо", "Дивитися демо"}},
    {{"Water route only", "Nur auf dem Wasser", "Sur l’eau uniquement", "Solo por agua", "Solo in acqua", "Только по воде", "Лише по воді"}},
    {{"Weapons", "Waffen", "Armes", "Armas", "Armi", "Оружие", "Зброя"}},
    {{"Wheel", "Mausrad", "Molette", "Rueda", "Rotella", "Колесо", "Коліщатко"}},
    {{"Wheel / Q / E", "Rad / Q / E", "Molette / Q / E", "Rueda / Q / E", "Rotella / Q / E", "Колесо / Q / E", "Коліщатко / Q / E"}},
    {{"Wheels", "Räder", "Roues", "Ruedas", "Ruote", "Колёса", "Колеса"}},
    {{"Wind Cape", "Kap der Winde", "Cap des vents", "Cabo del Viento", "Capo dei venti", "Мыс Ветров", "Мис Вітрів"}},
    {{"Workshop", "Werkstatt", "Atelier", "Taller", "Officina", "Мастерская", "Майстерня"}},
    {{"Zoom / rotate", "Zoom / drehen", "Zoom / rotation", "Zoom / girar", "Zoom / ruota", "Масштаб / поворот", "Масштаб / поворот"}},
};

constexpr bool validTable() {
    Text previous;
    for (const auto& row : rows) {
        if (row.label[0] <= previous) return false;
        previous = row.label[0];
        for (auto item : row.label)
            if (item.empty()) return false;
    }
    return true;
}
static_assert(validTable(), "Sort all English keys, remove duplicates and fill every translation");

const Row* findRow(Text key) {
    const auto it = std::lower_bound(std::begin(rows), std::end(rows), key,
        [](const Row& row, Text value) { return row.label[0] < value; });
    return it != std::end(rows) && it->label[0] == key ? it : nullptr;
}

} // namespace

const char* languageName(Language lang) {
    return names[unsigned(lang) < count ? int(lang) : 0];
}

bool hasTranslation(std::string_view key) {
    return findRow(key) != nullptr;
}

std::span<const std::string_view> translationKeys() {
    static constexpr auto keys = [] {
        std::array<Text, std::size(rows)> result{};
        for (std::size_t i = 0; i < result.size(); ++i) result[i] = rows[i].label[0];
        return result;
    }();
    return keys;
}

std::string_view tr(std::string_view key, Language lang) {
    if (unsigned(lang) >= count) return key;
    if (const auto* row = findRow(key)) return row->label[int(lang)];
    return key;
}

// Compact card labels. Tooltips use the full catalog names.
std::string_view shortName(std::string_view key, Language lang) {
    if (key == "Machine gun turret") return tr("MG turret",lang);
    if (key == "Scout helicopter") return tr("Scout heli",lang);
    if (key == "Missile battery") return tr("Missiles",lang);
    if (key == "Headquarters" && (lang == Language::Spanish || lang == Language::Italian))
        return tr("HQ",lang);
    if (key == "Repair pad" && (lang == Language::French || lang == Language::Spanish || lang == Language::Italian))
        return tr("Repair bay",lang);
    return tr(key,lang);
}

} // namespace tc
