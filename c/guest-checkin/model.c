/* SPDX-FileCopyrightText: Copyright (C) Alexander R. Croft */
/* SPDX-License-Identifier: MIT */
/* The front desk's data: see model.h. */
#include "model.h"

#include <stdio.h>
#include <string.h>

/* One row per `Str`: English, German, Japanese, Arabic, Vietnamese. */
static const char *const TABLE[S_COUNT][LANG_COUNT] = {
    [S_TITLE] = {"Guest check-in", "Gästeanmeldung", "チェックイン受付", "تسجيل وصول النزلاء", "Đón khách nhận phòng"},
    [S_TODAY] = {"Hotel Aurelia, Tuesday 3 November", "Hotel Aurelia, Dienstag, 3. November", "ホテル・アウレリア 11月3日(火)", "فندق أوريليا، الثلاثاء 3 نوفمبر", "Khách sạn Aurelia, thứ Ba, ngày 3 tháng 11"},
    [S_LANGUAGE] = {"Interface language", "Sprache der Benutzeroberfläche", "表示言語", "لغة الواجهة", "Ngôn ngữ giao diện"},
    [S_ARRIVALS] = {"Today's arrivals", "Heutige Anreisen", "本日のご到着", "وصول اليوم", "Khách đến hôm nay"},
    [S_PROGRESS] = {"{n} of {m} checked in", "{n} von {m} eingecheckt", "{m}名中{n}名チェックイン済み", "تم تسجيل {n} من {m}", "Đã nhận phòng {n} trên {m} khách"},
    [S_EXPECTED] = {"Expected", "Erwartet", "到着予定", "متوقع", "Đang chờ"},
    [S_IN_ROOM] = {"Room {r}", "Zimmer {r}", "{r}号室", "غرفة {r}", "Phòng {r}"},
    [S_NO_SHOW] = {"No-show", "Nichtanreise", "不泊", "لم يحضر", "Không đến"},
    [S_TAB_LABEL] = {"Guest record", "Gästedatensatz", "宿泊者情報", "بيانات النزيل", "Hồ sơ khách"},
    [S_TAB_PASSPORT] = {"Registration", "Meldescheinangaben", "宿泊者登録", "التسجيل", "Đăng ký"},
    [S_TAB_ROOM] = {"Room and stay", "Zimmerzuweisung und Aufenthaltsdauer", "お部屋とご滞在", "الغرفة والإقامة", "Phòng và thời gian lưu trú"},
    [S_TAB_NOTE] = {"Guest's note", "Besondere Gästewünsche", "ご要望", "ملاحظة النزيل", "Ghi chú của khách"},
    [S_NAME] = {"Name as shown on the passport", "Vollständiger Name laut Reisepass oder Personalausweis", "パスポート記載のお名前", "الاسم كما في جواز السفر", "Họ tên ghi trên hộ chiếu"},
    [S_LATIN] = {"Name in Latin letters", "Name in lateinischer Umschrift", "ローマ字のお名前", "الاسم بالأحرف اللاتينية", "Họ tên bằng chữ Latinh"},
    [S_ORIGIN] = {"Travelling from", "Herkunftsort", "ご出発地", "قادم من", "Đến từ"},
    [S_PASSPORT] = {"Passport seen and details copied", "Reisepass vorgelegt und Ausweisdaten übernommen", "パスポートを確認し、記入しました", "تم الاطلاع على جواز السفر ونسخ بياناته", "Đã kiểm tra hộ chiếu và ghi lại thông tin"},
    [S_ROOM] = {"Assigned room", "Zugewiesene Zimmerkategorie und Zimmernummer", "ご案内するお部屋", "الغرفة المخصصة", "Phòng được xếp"},
    [S_ROOM_HELP] = {"The room number appears on the arrivals list after check-in.", "Die Zimmernummer erscheint nach der Anmeldung in der Anreiseliste.", "チェックイン後、部屋番号が到着一覧に表示されます。", "يظهر رقم الغرفة في قائمة الوصول بعد التسجيل.", "Số phòng hiện trong danh sách khách đến sau khi nhận phòng."},
    [S_ROOM_118] = {"118, next to the lift", "118, direkt neben dem Personenaufzug", "118号室(エレベーター横)", "118، بجوار المصعد", "118, cạnh thang máy"},
    [S_ROOM_214] = {"214, garden view", "214, Gartenblick", "214号室(庭側)", "214، إطلالة على الحديقة", "214, nhìn ra vườn"},
    [S_ROOM_305] = {"305, quiet courtyard side", "305, ruhige Innenhofseite", "305号室(静かな中庭側)", "305، جهة الفناء الهادئة", "305, phía sân trong yên tĩnh"},
    [S_ROOM_412] = {"412, sea view", "412, Meerblick", "412号室(海側)", "412، إطلالة على البحر", "412, nhìn ra biển"},
    [S_ROOM_508] = {"508, suite with connecting door", "508, Familiensuite mit Verbindungstür", "508号室(コネクティングスイート)", "508، جناح بباب موصل", "508, phòng suite có cửa thông"},
    [S_ROOM_620] = {"620, top-floor double", "620, Dachgeschoss-Doppelzimmer", "620号室(最上階ツイン)", "620، غرفة مزدوجة في الطابق الأخير", "620, phòng đôi tầng thượng"},
    [S_NOTE] = {"Note from the guest", "Anmerkungen und besondere Wünsche des Gastes", "お客様からのご要望", "ملاحظة من النزيل", "Ghi chú của khách"},
    [S_NOTE_HELP] = {"Housekeeping sees this note exactly as written.", "Die Hauswirtschaft sieht diese Anmerkung im Wortlaut.", "客室係にはこの文面のまま伝わります。", "يرى قسم التدبير هذه الملاحظة كما كُتبت.", "Bộ phận buồng phòng thấy đúng nội dung này."},
    [S_CHECK_IN] = {"Check in", "Anmeldung abschließen und Zimmerschlüssel ausgeben", "チェックインする", "تسجيل الوصول", "Nhận phòng"},
    [S_UNDO] = {"Undo check-in", "Anmeldung rückgängig machen", "チェックインを取り消す", "إلغاء تسجيل الوصول", "Hủy nhận phòng"},
    [S_ACTIONS] = {"Front-desk actions", "Weitere Rezeptionsfunktionen", "フロント業務", "إجراءات الاستقبال", "Thao tác lễ tân"},
    [S_PRINT] = {"Print registration card", "Gästeregistrierungsformular ausdrucken", "宿泊者カードを印刷", "طباعة بطاقة التسجيل", "In phiếu đăng ký"},
    [S_WALK_IN] = {"Add a walk-in guest", "Laufkundschaft ohne Vorausreservierung erfassen", "予約なしのお客様を追加", "إضافة نزيل بلا حجز", "Thêm khách không đặt trước"},
    [S_MARK_NO_SHOW] = {"Mark as no-show", "Als Nichtanreise kennzeichnen", "不泊として記録", "وضع علامة عدم الحضور", "Đánh dấu không đến"},
    [S_LOG] = {"Desk log", "Rezeptionstagesprotokoll", "フロント記録", "سجل الاستقبال", "Nhật ký lễ tân"},
    [S_LOG_EMPTY] = {"Nothing logged yet this shift.", "In dieser Schicht wurde noch nichts protokolliert.", "このシフトの記録はまだありません。", "لا توجد سجلات في هذه المناوبة بعد.", "Ca này chưa có ghi nhận nào."},
    [S_LOG_IN] = {"{g} checked in to room {r}", "{g} in Zimmer {r} eingecheckt", "{g} 様が{r}号室にチェックイン", "تسجيل {g} في الغرفة {r}", "{g} đã nhận phòng {r}"},
    [S_LOG_UNDO] = {"Check-in undone for {g}", "Anmeldung für {g} zurückgenommen", "{g} 様のチェックインを取消", "إلغاء تسجيل {g}", "Đã hủy nhận phòng của {g}"},
    [S_LOG_PRINT] = {"Registration card printed for {g}", "Meldeschein für {g} gedruckt", "{g} 様の宿泊者カードを印刷", "طباعة بطاقة {g}", "Đã in phiếu đăng ký của {g}"},
    [S_LOG_WALK] = {"New walk-in guest added", "Neuer Gast ohne Reservierung erfasst", "予約なしのお客様を追加", "إضافة نزيل بلا حجز", "Đã thêm khách không đặt trước"},
    [S_LOG_NO_SHOW] = {"{g} marked as no-show", "{g} als Nichtanreise gekennzeichnet", "{g} 様を不泊として記録", "وضع علامة عدم الحضور على {g}", "{g} được đánh dấu không đến"},
    [S_NEED_PASSPORT] = {"See the passport before checking in.", "Vor der Anmeldung bitte den Reisepass prüfen.", "チェックイン前にパスポートをご確認ください。", "يجب الاطلاع على جواز السفر قبل التسجيل.", "Hãy kiểm tra hộ chiếu trước khi nhận phòng."},
    [S_NEED_NAME] = {"Enter the guest's name first.", "Bitte zuerst den Namen des Gastes eingeben.", "先にお名前を入力してください。", "أدخل اسم النزيل أولًا.", "Hãy nhập họ tên khách trước."},
    [S_WALK_NAME] = {"New walk-in guest", "Neuer Gast ohne Reservierung", "予約なしのお客様", "نزيل جديد بلا حجز", "Khách mới không đặt trước"},
};

static const char *const CODES[LANG_COUNT] = {"en", "de", "ja", "ar", "vi"};

const char *tr(Lang lang, Str id) { return TABLE[id][lang]; }

Lang lang_from_code(const char *code) {
  int i;
  for (i = 0; i < LANG_COUNT; i++)
    if (strcmp(code, CODES[i]) == 0) return (Lang)i;
  return LANG_EN;
}

const char *lang_code(Lang lang) { return CODES[lang]; }
const char *lang_dir(Lang lang) { return lang == LANG_AR ? "rtl" : "ltr"; }

void fill(char *out, size_t size, const char *tmpl, const char *g, const char *r, const char *n,
          const char *m) {
  size_t used = 0;
  if (size == 0) return;
  while (*tmpl && used + 1 < size) {
    const char *with = NULL;
    if (tmpl[0] == '{' && tmpl[1] && tmpl[2] == '}')
      with = tmpl[1] == 'g' ? g : tmpl[1] == 'r' ? r : tmpl[1] == 'n' ? n : tmpl[1] == 'm' ? m : NULL;
    if (with != NULL) {
      size_t len = strlen(with);
      if (len > size - 1 - used) len = size - 1 - used;
      memcpy(out + used, with, len);
      used += len;
      tmpl += 3;
    } else {
      out[used++] = *tmpl++;
    }
  }
  out[used] = '\0';
}

static void put(char *dst, size_t size, const char *src) { snprintf(dst, size, "%s", src); }

static void add_guest(Desk *d, const char *id, const char *name, const char *latin,
                      const char *origin, const char *note, const char *room) {
  Guest *g = &d->guests[d->count++];
  memset(g, 0, sizeof *g);
  put(g->id, sizeof g->id, id);
  put(g->name, sizeof g->name, name);
  put(g->latin, sizeof g->latin, latin);
  put(g->origin, sizeof g->origin, origin);
  put(g->note, sizeof g->note, note);
  put(g->room, sizeof g->room, room);
}

void desk_init(Desk *d) {
  memset(d, 0, sizeof *d);
  d->lang = LANG_EN;
  d->problem = -1;
  put(d->tab, sizeof d->tab, "passport");
  add_guest(d, "misaki", "田中 美咲", "Tanaka Misaki", "大阪",
            "海側の静かなお部屋を希望します。到着は夜九時ごろの予定です。", "412");
  add_guest(d, "layla", "ليلى الحداد", "Layla Al-Haddad", "الإسكندرية",
            "MS 985 من القاهرة: أصل بعد منتصف الليل، وأحتاج إلى غرفة قريبة من المصعد.", "118");
  add_guest(d, "nikos", "Νίκος Παπαδόπουλος", "Nikos Papadopoulos", "Θεσσαλονίκη",
            "Παρακαλώ ένα ήσυχο δωμάτιο με θέα στον κήπο· φτάνω γύρω στις δέκα το πρωί.", "214");
  add_guest(d, "anastasia", "Анастасия Воробьёва", "Anastasia Vorobyova", "Санкт-Петербург",
            "Прошу номер на верхнем этаже. Приеду поздно вечером, ключ оставьте на стойке.", "508");
  add_guest(d, "ngoc", "Nguyễn Thị Hồng Ngọc", "Nguyen Thi Hong Ngoc", "Thành phố Hồ Chí Minh",
            "Xin phòng yên tĩnh, tôi sẽ đến muộn sau chuyến bay đêm. Cảm ơn quý khách sạn rất nhiều.", "305");
  add_guest(d, "hannelore", "Hannelore Grünwald-Straßburger", "Hannelore Gruenwald-Strassburger",
            "Donaueschingen",
            "Bitte die Haftpflichtversicherungsbestätigung und die Kurtaxenabrechnungsunterlagen an die Rechnungsprüfungsabteilung weiterleiten.",
            "620");
}

Guest *desk_current(Desk *d) { return &d->guests[d->selected]; }

size_t desk_checked_in(const Desk *d) {
  size_t i, n = 0;
  for (i = 0; i < d->count; i++)
    if (d->guests[i].checked_in) n++;
  return n;
}

const char *desk_display_name(const Desk *d, const Guest *g) {
  return g->name[0] ? g->name : tr(d->lang, S_WALK_NAME);
}

void desk_status(const Desk *d, const Guest *g, char *out, size_t size) {
  if (g->no_show)
    put(out, size, tr(d->lang, S_NO_SHOW));
  else if (g->checked_in)
    fill(out, size, tr(d->lang, S_IN_ROOM), NULL, g->room, NULL, NULL);
  else
    put(out, size, tr(d->lang, S_EXPECTED));
}

/* A name inside a sentence is isolated (FSI ... PDI), so an Arabic name at the
 * start of a Vietnamese sentence cannot turn the sentence around. */
void desk_log_line(const Desk *d, const LogEntry *e, char *out, size_t size) {
  char iso[MAX_TEXT + 8];
  static const Str ids[] = {S_LOG_IN, S_LOG_UNDO, S_LOG_PRINT, S_LOG_WALK, S_LOG_NO_SHOW};
  snprintf(iso, sizeof iso, "\xE2\x81\xA8%s\xE2\x81\xA9", e->guest);
  fill(out, size, tr(d->lang, ids[e->kind]), iso, e->room, NULL, NULL);
}

void desk_log_add(Desk *d, LogKind kind, const char *guest, const char *room) {
  LogEntry *e;
  if (d->nlog == MAX_LOG) return;
  e = &d->log[d->nlog++];
  e->kind = kind;
  put(e->guest, sizeof e->guest, guest ? guest : "");
  put(e->room, sizeof e->room, room ? room : "");
}

bool desk_add_walk_in(Desk *d) {
  char id[24];
  if (d->count == MAX_GUESTS) return false;
  snprintf(id, sizeof id, "walk-%d", ++d->walk_ins);
  add_guest(d, id, "", "", "", "", "305");
  d->selected = d->count - 1;
  put(d->tab, sizeof d->tab, "passport");
  return true;
}
