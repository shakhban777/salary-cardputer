#include <M5Cardputer.h>
#include <Preferences.h>
#include <bootloader_random.h>
#include <esp_system.h>
#include "rates.h"
#include "settings.h"
#include "sync.h"
#include "scan.h"

extern const char initialRates[] asm("_binary_rates_2026_12_17_json_start");

namespace {
using namespace salary;

constexpr int snapshotDate = 20261217;

enum Page { Current, Next, Graph, Settings };
enum Editor { Closed, Salary, Bonus, Ssid, Password, Reset, Forget, Networks };
WifiList networks;
bool scanning = false;
int selected = 0;
struct Terms {
    int usd = 100;
    int month = 0;
    double manual = -1;
};

Preferences prefs;
ProtectedSettings settings;
bool settingsError = false;
Terms terms;
String savedSsid;
char password[64] = {};
size_t passwordLength = 0;
SyncResult data;
Page page = Current;
Editor editor = Closed;
Series series = Rate;
int point = 11;
bool busy = false, replaceNumber = false;
String input, pendingSsid, error, status;
bool showingResult = false;
uint32_t syncTick = 0, resultSince = 0;
uint32_t lastInput = 0;
bool dimmed = false;

constexpr uint32_t bg = 0x0b1625, panel = 0x172c42, ink = 0xf4f8ff;
constexpr uint32_t muted = 0xa7bfd6, mint = 0x59f0c5, gold = 0xffc665;
M5Canvas canvas(&M5Cardputer.Display);
const char* months[] = {"Январь", "Февраль", "Март", "Апрель", "Май", "Июнь",
                        "Июль", "Август", "Сентябрь", "Октябрь", "Ноябрь", "Декабрь"};

String two(int n) { return (n < 10 ? "0" : "") + String(n); }

String ratesDate() {
    return "Курсы от " + two(data.date % 100) + "." + two(data.date / 100 % 100);
}

String period(int m) {
    return String(months[m % 12]) + " " + String(m / 12);
}

String amount(double value) {
    char buffer[28];
    snprintf(buffer, sizeof(buffer), "%.2f", value);
    String s(buffer);
    for (int i = s.indexOf('.') - 3; i > 0; i -= 3) {
        s = s.substring(0, i) + " " + s.substring(i);
    }
    s.replace('.', ',');
    return s;
}

double manual() {
    return terms.month == data.history.last ? terms.manual : -1;
}

void label(int x, int y, const String& s, uint32_t color = ink, bool right = false) {
    canvas.setFont(&fonts::efontJA_14);
    canvas.setTextColor(color);
    canvas.drawString(s, right ? x - canvas.textWidth(s) : x, y);
}

void row(int y, const String& name, const String& value, uint32_t color = ink) {
    label(6, y, name, muted);
    label(234, y, value, color, true);
}

void bar(int y, const String& left, const String& right = "") {
    canvas.fillRect(0, y, 240, 18, panel);
    label(6, y + 2, left, mint);
    label(234, y + 2, right, ink, true);
}

int headline(const String& value) {
    canvas.setFont(&fonts::FreeSansBold12pt7b);
    if (canvas.textWidth(value) > 130) canvas.setFont(&fonts::FreeSansBold9pt7b);
    canvas.setTextColor(mint);
    int x = 234 - canvas.textWidth(value);
    canvas.drawString(value, x, 21);
    return x;
}

String payDate(int month, int target) {
    return two(payDay(month, target)) + "." + two(month % 12 + 1);
}

String syncLabel(const String& fallback) {
    if (busy) {
        // Reserve three cells in the fixed-width font for the right-aligned dots.
        static const char* frames[] = {"Загрузка.  ", "Загрузка.. ", "Загрузка..."};
        return frames[(syncTick / 350) % 3];
    }
    return showingResult ? status : fallback;
}

void drawPay() {
    const History& history = data.history;
    int month = history.last + (page == Next);
    auto forecasted = forecast(history, terms.usd, manual());
    Pay pay = page == Current ? forecasted.current : forecasted.next;
    String note = page == Next ? String("Прогноз") : ratesDate();
    bar(0, period(month), settingsError ? "Сбой настроек" : syncLabel(note));
    int amountLeft = headline(amount(pay.net));
    label(6, 26, amountLeft < 104 ? "На руки, р." : "На руки, руб.", mint);
    row(47, "Остаток " + payDate(month, 14), amount(pay.balance));
    row(64, "Аванс " + payDate(month, 29), amount(pay.advance));
    row(81, "Начислено", amount(pay.gross), muted);
    row(98, "НДФЛ", amount(pay.tax), gold);
    String bonus = String(pay.bonus) + "%";
    if (page == Current && manual() >= 0) bonus += "*";
    bar(117, "USD " + amount(history.at(month - 1)) + "  Бонус " + bonus, "[4] Меню");
}

void drawGraph() {
    const char* names[] = {"Курс доллара", "Начислено", "На руки", "НДФЛ"};
    double values[12];
    chart(data.history, terms.usd, series, values);
    double low = values[0], high = values[0];
    for (double v : values) {
        if (v < low) low = v;
        if (v > high) high = v;
    }
    bar(0, names[series], syncLabel(period(data.history.last - 11 + point)));
    label(6, 26, series == Rate ? "руб. за 1 $" : "руб.", muted);
    headline(amount(values[point]));
    int prior = 0;
    for (int i = 0; i < 12; ++i) {
        int x = 10 + i * 20;
        int y = high > low ? 91 - int((values[i] - low) * 39 / (high - low)) : 72;
        if (i == point) canvas.drawFastVLine(x, 49, 47, panel);
        if (i) canvas.drawLine(x - 20, prior, x, y, mint);
        canvas.fillCircle(x, y, i == point ? 4 : 2, i == point ? gold : mint);
        label(x - 6, 99, two((data.history.last - 11 + i) % 12 + 1), i == point ? gold : muted);
        prior = y;
    }
    bar(117, "[←/→] Месяц  [G] График", "[4] Меню");
}

void drawSettings() {
    bar(0, "Salary | Меню", ratesDate() + "." + two(data.date / 10000 % 100));
    row(21, "[S] Оклад", String(terms.usd) + " USD");
    row(37, "[B] Бонус", manual() < 0 ? "Авто" : amount(manual()) + "%");
    row(53, "[W] Wi-Fi", savedSsid.isEmpty() ? "Настроить" : savedSsid.substring(0, 20));
    row(69, "[R] Обновить курсы", syncLabel(status), gold);
    label(6, 85, "[X] Забыть сеть", muted);
    label(6, 101, "[Z] Сбросить оклад и бонус", muted);
    if (settingsError) bar(117, "Ошибка чтения настроек");
    else bar(117, "[1/2] Выплаты [3] График", "[Tab] >");
}

void openNetworks() {
    editor = Networks;
    if (scanning) return;
    selected = networks.count = 0;
    scanning = beginScan();
    networks.error = scanning ? 0 : ESP_ERR_NO_MEM;
}

void drawNetworks() {
    if (scanning) {
        bar(0, "Wi-Fi", "2,4 ГГц");
        label(6, 52, "Ищем сети...", gold);
        bar(117, "[Tab] Отмена");
        return;
    }
    bar(0, "Wi-Fi", networks.count ? String(selected + 1) + "/" + String(networks.count) : "");
    if (!networks.count) {
        label(6, 36, networks.error ? "Ошибка поиска " + String(networks.error) :
              networks.records ? "Сети без имени" : "Сети не найдены", gold);
        if (!networks.error) {
            label(6, 58, "Каналы " + String(networks.channels) + "   Записи " + String(networks.records), muted);
        }
    }
    int first = selected / 4 * 4;
    for (int i = first; i < first + 4 && i < networks.count; ++i) {
        int y = 21 + (i - first) * 18;
        if (i == selected) canvas.fillRoundRect(4, y, 232, 18, 3, panel);
        label(8, y + 1, networks.names[i], i == selected ? mint : ink);
    }
    label(6, 98, "[M] Вручную  [R] Повторить", muted);
    bar(117, networks.count ? "[↑/↓] [Enter] Выбор" : "", "[Tab] Назад");
}

void drawEditor() {
    if (editor == Networks) return drawNetworks();
    const char* titles[] = {"", "Оклад в USD", "Бонус, %", "Имя сети Wi-Fi", "Пароль Wi-Fi",
                            "Сбросить оклад и бонус?", "Забыть сеть Wi-Fi?"};
    bar(0, titles[editor], editor == Bonus ? period(data.history.last) : "");
    if (editor == Reset || editor == Forget) {
        label(6, 49, editor == Reset ? "Оклад 100 USD, бонус по курсу" : "Имя сети и пароль будут удалены");
    } else {
        String text = input;
        if (editor == Password) {
            for (size_t i = 0; i < passwordLength; ++i) text += '*';
        }
        if (text.length() > 29) text = text.substring(text.length() - 29);
        canvas.fillRoundRect(5, 32, 230, 25, 4, panel);
        label(10, 37, text + "_", replaceNumber ? gold : ink);
        const char* hints[] = {"", "Целое число от 1 до 999 999", "Пусто = авто, 0 = без бонуса",
                               "Сеть 2,4 ГГц, до 32 символов", "8-63 символа или пустое поле"};
        label(6, 67, hints[editor], muted);
    }
    label(6, 93, editor == Password && error.isEmpty() ? pendingSsid : error, gold);
    const char* actions[] = {"", "Сохранить", "Сохранить", "Далее", "Подключить", "Сбросить", "Забыть"};
    bar(117, String("[Enter] ") + actions[editor], "[Tab] Отмена");
}

void draw() {
    canvas.fillScreen(bg);
    if (editor != Closed) drawEditor();
    else if (page == Settings) drawSettings();
    else if (page == Graph) drawGraph();
    else drawPay();
    canvas.pushSprite(0, 0);
}

void edit(Editor field) {
    mbedtls_platform_zeroize(password, sizeof(password));
    passwordLength = 0;
    editor = field;
    replaceNumber = field == Salary || field == Bonus;
    error = "";
    input = "";
    if (field == Ssid) input = savedSsid;
    if (field == Salary) input = String(terms.usd);
    if (field == Bonus && manual() >= 0) input = String(manual(), 2);
}

bool validNetwork(const Network& network) {
    return !network.ssid[32] && !network.password[63];
}

bool validTerms(const Terms& t) {
    return t.usd >= 1 && t.usd <= 999999 && t.manual >= -1 && t.manual <= 9999;
}

void refresh(bool startup = false) {
    if (busy) return;
    Network network;
    if (!settings.load(prefs, "wifi_v1", "wifi", network, validNetwork)) {
        settingsError = true;
        status = "Сбой Wi-Fi";
    } else {
        savedSsid = network.ssid;
        if (!savedSsid.isEmpty()) {
            busy = startSync(network);
            if (!busy) status = "Нет памяти";
        } else if (!startup) status = "Wi-Fi по [W]";
    }
    showingResult = !busy && !startup;
    syncTick = resultSince = millis();
    mbedtls_platform_zeroize(&network, sizeof(network));
}

void finishSync(const SyncResult& result) {
    busy = false;
    showingResult = true;
    resultSince = millis();
    if (result.status == 200) {
        data = result;
        status = prefs.putBytes("rates", &data, sizeof(data)) == sizeof(data) ?
                 "Обновлены" : "Не сохранены";
    } else {
        switch (result.status) {
            case NoWifi: status = "Нет Wi-Fi"; break;
            case NoClock: status = "Сбой часов"; break;
            case BadData: status = "Ошибка данных"; break;
            default: status = result.status < 0 ? "Ошибка сети" : "HTTP " + String(result.status);
        }
    }
}

void save() {
    if (editor == Ssid) {
        if (input.isEmpty()) { error = "Введи имя сети"; return; }
        pendingSsid = input;
        return edit(Password);
    }
    if (editor == Password || editor == Forget) {
        Network next;
        if (editor == Password) {
            if (passwordLength > 0 && passwordLength < 8) { error = "Минимум 8 знаков"; return; }
            pendingSsid.toCharArray(next.ssid, sizeof(next.ssid));
            memcpy(next.password, password, passwordLength);
        }
        bool saved = settings.save(prefs, "wifi_v1", next);
        mbedtls_platform_zeroize(&next, sizeof(next));
        if (!saved) {
            error = "Ошибка сохранения"; return;
        }
        bool connecting = editor == Password;
        edit(Closed);
        if (connecting) refresh();
        else {
            savedSsid = "";
            status = "Без сети";
        }
        return;
    }
    Terms next = terms;
    if (editor == Salary) {
        next.usd = input.toInt();
        if (!next.usd) { error = "Укажи оклад"; return; }
    } else if (editor == Bonus) {
        int dot = input.indexOf('.');
        if (input == "." || (dot >= 0 && int(input.length()) - dot > 3) || input.toDouble() > 9999) {
            error = "До 9999%, до 2 знаков дроби"; return;
        }
        next.manual = input.isEmpty() ? -1 : input.toDouble();
        next.month = data.history.last;
    } else next = Terms{};
    if (!settings.save(prefs, "terms_v1", next)) {
        error = "Ошибка сохранения"; return;
    }
    terms = next;
    edit(Closed);
}

void handleKey(char key) {
    if (editor == Networks) {
        if (key == '\t') edit(Closed);
        else if (!scanning) {
            int n = networks.count;
            switch (tolower(key)) {
                case 'r': openNetworks(); break;
                case 'm': edit(Ssid); input = ""; break;
                // Cardputer reports the arrow keys as ; . , / even with Fn.
                case ';': case ',': case 'a': if (n) selected = (selected + n - 1) % n; break;
                case '.': case '/': case 'd': if (n) selected = (selected + 1) % n; break;
                case '\r':
                    if (n) {
                        pendingSsid = networks.names[selected];
                        edit(Password);
                    }
                    break;
            }
        }
        return;
    }
    if (editor != Closed) {
        error = "";
        if (key == '\t') edit(Closed);
        else if (key == '\r') save();
        else if (key == '\b') {
            replaceNumber = false;
            if (editor == Password && passwordLength) password[--passwordLength] = 0;
            else if (input.length()) input.remove(input.length() - 1);
        } else if (editor == Password) {
            if (passwordLength < sizeof(password) - 1) password[passwordLength++] = key;
            else error = "Достигнут предел длины";
        } else if (editor == Ssid) {
            if (input.length() < 32u) input += key;
            else error = "Достигнут предел длины";
        } else if (editor == Salary || editor == Bonus) {
            if (key == ',') key = '.';
            if (key == '.' && editor == Bonus) {
                if (replaceNumber) input = "";
                if (input.indexOf('.') < 0) input += key;
                replaceNumber = false;
            } else if (key >= '0' && key <= '9') {
                if (replaceNumber) input = "";
                replaceNumber = false;
                if (input.length() < (editor == Salary ? 6u : 7u)) input += key;
                else error = "Достигнут предел длины";
            }
        }
        return;
    }
    if (key >= '1' && key <= '4') page = Page(key - '1');
    switch (tolower(key)) {
        case '\t': page = Page((page + 1) % 4); break;
        case 's': edit(Salary); break;
        case 'b': page = Current; edit(Bonus); break;
        case 'z': if (page == Settings) edit(Reset); break;
        case 'x': if (page == Settings && !busy) edit(Forget); break;
        case 'w': page = Settings; if (!busy) openNetworks(); break;
        case 'r': if (!scanning) refresh(); break;
        case 'g':
            if (page == Graph) series = Series((series + 1) % 4);
            page = Graph;
            break;
        case 'a': case ',': if (page == Graph) point = (point + 11) % 12; break;
        case 'd': case '/': if (page == Graph) point = (point + 1) % 12; break;
    }
}

// Track physical keys so releasing Shift does not enter a password character twice.
void keyboard() {
    static uint64_t previous = 0;
    auto& kb = M5Cardputer.Keyboard;
    uint64_t down = 0;
    for (auto position : kb.keyList()) {
        uint64_t bit = 1ULL << (position.y * 14 + position.x);
        down |= bit;
        if (previous & bit) continue;
        auto first = kb.getKeyValue(position).value_first;
        char key = 0;
        if (first == KEY_ENTER) key = '\r';
        else if (first == KEY_TAB) key = '\t';
        else if (first == KEY_BACKSPACE) key = '\b';
        else if (first >= 32 && first <= 126) key = kb.getKey(position);
        if (!key) continue;
        lastInput = millis();
        if (dimmed) {
            M5Cardputer.Display.setBrightness(128);
            dimmed = false;
        }
        handleKey(key);
        draw();
    }
    previous = down;
}
}

void setup() {
    // Keep the original NVS identifier so upgrades can read saved settings.
    Preferences keys;
    bool opened = prefs.begin("kopeika") && keys.begin("salary_keys");
    // Seed the DRBG with hardware entropy before peripherals start using the ADC.
    bootloader_random_enable();
    bool ready = opened && settings.begin(keys, !prefs.isKey("wifi_v1") && !prefs.isKey("terms_v1"),
        [](void*, unsigned char* buf, size_t len) -> int { esp_fill_random(buf, len); return 0; });
    bootloader_random_disable();
    keys.end();
    settingsError = !ready || !settings.load(prefs, "terms_v1", "terms", terms, validTerms);
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);
    auto& lcd = M5Cardputer.Display;
    // M5GFX already accounts for the Cardputer ADV panel's 90-degree mounting.
    lcd.setRotation(0);
    lcd.setBrightness(128);
    canvas.setColorDepth(16);
    if (!canvas.createSprite(240, 135)) {
        canvas.setColorDepth(8);
        canvas.createSprite(240, 135);
    }
    if (prefs.getBytes("rates", &data, sizeof(data)) == sizeof(data) && data.history.valid()) {
        status = "Сохранённые";
    } else {
        data.date = snapshotDate;
        parseRates(initialRates, monthKey(2026, 12), data.history);
        status = "Из прошивки";
    }
    if (ready) refresh(true);
    draw();
}

void loop() {
    M5Cardputer.update();
    keyboard();
    if (scanning && pollScan(networks)) {
        scanning = false;
        if (editor == Networks) draw();
    }
    SyncResult result;
    if (busy && editor != Bonus && pollSync(result)) {
        finishSync(result);
        draw();
    }
    uint32_t now = millis();
    if (busy && now - syncTick >= 350) {
        syncTick = now;
        if (editor == Closed) draw();
    }
    if (showingResult && now - resultSince >= 3500) {
        showingResult = false;
        if (editor == Closed && page != Settings) draw();
    }
    if (!dimmed && millis() - lastInput > 60000) {
        M5Cardputer.Display.setBrightness(28);
        dimmed = true;
    }
    delay(10);
}
