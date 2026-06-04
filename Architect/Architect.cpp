/*
 * fibonacci_asm_fixed.cpp
 * Visual Studio x86 (Win32)
 */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <iostream>
#include <cstdint>
#include <cstring>

#define MAX_LIMBS  110
#define FIB_MAX    17000
#define BIG_SZ     (MAX_LIMBS * 4 + 4)
#define BIG_SZ_X2  (BIG_SZ * 2)

struct BigNum {
    uint32_t d[MAX_LIMBS];
    uint32_t n;
};

static_assert(sizeof(BigNum) == BIG_SZ, "sizeof(BigNum) != BIG_SZ");

static BigNum fib_table[FIB_MAX];

// =========================================================================
// big_add: dst += src
// =========================================================================
static void big_add(BigNum* dst, const BigNum* src)
{
    uint32_t carry = 0;
    uint32_t n = dst->n > src->n ? dst->n : src->n;
    for (uint32_t i = 0; i < n; i++) {
        uint64_t sum = (uint64_t)(i < dst->n ? dst->d[i] : 0)
            + (uint64_t)(i < src->n ? src->d[i] : 0)
            + carry;
        dst->d[i] = (uint32_t)(sum & 0xFFFFFFFF);
        carry = (uint32_t)(sum >> 32);
        if (i >= dst->n) dst->n = i + 1;
    }
    if (carry && n < MAX_LIMBS) {
        dst->d[n] = carry;
        dst->n = n + 1;
    }
}

// =========================================================================
// build_fib_table
// =========================================================================
static void build_fib_table()
{
    __asm {
        push  edi
        lea   edi, fib_table
        xor eax, eax
        mov   ecx, BIG_SZ / 4
        f0z:
        mov[edi], eax
            add   edi, 4
            dec   ecx
            jnz   f0z
            mov   dword ptr[fib_table + MAX_LIMBS * 4], 1
            pop   edi
    }
    __asm {
        push  edi
        lea   edi, [fib_table + BIG_SZ]
        xor eax, eax
        mov   ecx, BIG_SZ / 4
        f1z:
        mov[edi], eax
            add   edi, 4
            dec   ecx
            jnz   f1z
            mov   dword ptr[fib_table + BIG_SZ], 1
            mov   dword ptr[fib_table + BIG_SZ + MAX_LIMBS * 4], 1
            pop   edi
    }
    __asm {
        push  ebx
        push  esi
        push  edi
        mov   ebx, 2
        bt_loop:
        cmp   ebx, FIB_MAX
            jge   bt_done
            mov   eax, ebx
            mov   ecx, BIG_SZ
            mul   ecx
            lea   esi, [fib_table + eax - BIG_SZ]
            lea   edi, [fib_table + eax]
            mov   ecx, BIG_SZ / 4
            bt_copy:
        mov   edx, [esi]
            mov[edi], edx
            add   esi, 4
            add   edi, 4
            dec   ecx
            jnz   bt_copy
            lea   ecx, [fib_table + eax - BIG_SZ_X2]
            push  ecx
            lea   ecx, [fib_table + eax]
            push  ecx
            call  big_add
            add   esp, 8
            inc   ebx
            jmp   bt_loop
            bt_done :
        pop   edi
            pop   esi
            pop   ebx
    }
}

// =========================================================================
// big_to_string (чистый C++)
// =========================================================================
static void big_to_string(int index, char* buf)
{
    static uint32_t tmp_d[MAX_LIMBS];
    static char     dbuf[4500];

    BigNum* src = &fib_table[index];
    memcpy(tmp_d, src->d, MAX_LIMBS * 4);
    uint32_t tmp_n = src->n;
    int dcnt = 0;

    if (tmp_n == 1 && tmp_d[0] == 0) { buf[0] = '0'; buf[1] = 0; return; }

    while (true) {
        while (tmp_n > 1 && tmp_d[tmp_n - 1] == 0) tmp_n--;
        if (tmp_n == 1 && tmp_d[0] == 0) break;
        uint64_t rem = 0;
        for (int i = (int)tmp_n - 1; i >= 0; i--) {
            uint64_t cur = rem * 0x100000000ULL + tmp_d[i];
            tmp_d[i] = (uint32_t)(cur / 10);
            rem = cur % 10;
        }
        dbuf[dcnt++] = (char)('0' + (int)rem);
    }
    for (int i = 0; i < dcnt; i++) buf[i] = dbuf[dcnt - 1 - i];
    buf[dcnt] = 0;
}

// =========================================================================
// has_k_zeroes / has_n_groups
// =========================================================================
static int has_k_zeroes(const char* s, int k)
{
    int result;
    __asm {
        push  ebx
        mov   esi, s
        mov   ecx, k
        xor ebx, ebx
        hk_loop :
        mov   al, [esi]
            test  al, al
            jz    hk_fail
            cmp   al, '0'
            je    hk_zero
            xor ebx, ebx
            inc   esi
            jmp   hk_loop
            hk_zero :
        inc   ebx
            cmp   ebx, ecx
            jge   hk_ok
            inc   esi
            jmp   hk_loop
            hk_ok :
        mov   result, 1
            jmp   hk_end
            hk_fail :
        mov   result, 0
            hk_end :
            pop   ebx
    }
    return result;
}

static int has_n_groups(const char* s, int n, int k)
{
    int result;
    __asm {
        push  ebx
        push  edi
        mov   esi, s
        mov   edi, n
        mov   ecx, k
        xor ebx, ebx
        xor edx, edx
        ng_loop :
        mov   al, [esi]
            test  al, al
            jz    ng_flush
            cmp   al, '0'
            je    ng_zero
            ng_flush :
        cmp   ebx, ecx
            jl    ng_reset
            inc   edx
            cmp   edx, edi
            jge   ng_ok
            ng_reset :
        xor ebx, ebx
            test  al, al
            jz    ng_fail
            inc   esi
            jmp   ng_loop
            ng_zero :
        inc   ebx
            inc   esi
            jmp   ng_loop
            ng_ok :
        mov   result, 1
            jmp   ng_end
            ng_fail :
        mov   result, 0
            ng_end :
            pop   edi
            pop   ebx
    }
    return result;
}

// =========================================================================
// Цвет и утилиты
// =========================================================================
static HANDLE hCon;
static const WORD C_WHITE = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
static const WORD C_RED = FOREGROUND_RED | FOREGROUND_INTENSITY;
static const WORD C_GREEN = FOREGROUND_GREEN | FOREGROUND_INTENSITY;
static const WORD C_YELLOW = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
static const WORD C_CYAN = FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY;
static const WORD C_GREY = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;

inline void clr(WORD c) { SetConsoleTextAttribute(hCon, c); }

static void cls()
{
    CONSOLE_SCREEN_BUFFER_INFO ci;
    GetConsoleScreenBufferInfo(hCon, &ci);
    DWORD written;
    COORD origin = { 0, 0 };
    DWORD cells = ci.dwSize.X * ci.dwSize.Y;
    FillConsoleOutputCharacterA(hCon, ' ', cells, origin, &written);
    FillConsoleOutputAttribute(hCon, ci.wAttributes, cells, origin, &written);
    SetConsoleCursorPosition(hCon, origin);
}

// Выводит число с подсветкой нулей, обрезая длинные
static void printHighlighted(const char* s, int max_chars = 100)
{
    int len = (int)strlen(s);
    int show = len > max_chars ? max_chars : len;
    for (int i = 0; i < show; i++) {
        if (s[i] == '0') { clr(C_RED); std::cout << s[i]; clr(C_WHITE); }
        else               std::cout << s[i];
    }
    if (len > max_chars)
        std::cout << "...[+" << (len - max_chars) << "]";
}

static int readInt(const char* prompt)
{
    int v;
    while (true) {
        clr(C_CYAN); std::cout << prompt; clr(C_WHITE);
        if (std::cin >> v && v > 0) return v;
        std::cin.clear(); std::cin.ignore(1024, '\n');
        clr(C_RED); std::cout << "  Введите число > 0!\n"; clr(C_WHITE);
    }
}

static void printHeader()
{
    clr(C_WHITE);
}

// =========================================================================
// Поиск с выводом блоками по BLOCK элементов
// Возвращает индекс найденного или -1
// =========================================================================
#define BLOCK 1000

static int searchTask1(int k)
{
    static char buf[4500];
    int found = -1;

    for (int base = 0; base < FIB_MAX && found < 0; base += BLOCK) {
        cls();
        printHeader();
        clr(C_YELLOW);
        std::cout << "  [ Задача 1 ]  Ищем первое F(i) с >= " << k
            << " нулями подряд\n";
        std::cout << "  Проверяем F(" << base << ")..F("
            << (base + BLOCK - 1 < FIB_MAX ? base + BLOCK - 1 : FIB_MAX - 1)
            << "):\n\n";
        clr(C_WHITE);

        for (int i = base; i < base + BLOCK && i < FIB_MAX; i++) {
            big_to_string(i, buf);
            bool hit = has_k_zeroes(buf, k) != 0;

            if (hit) clr(C_GREEN); else clr(C_GREY);
            std::cout << "  F(" << i << ") = ";
            clr(C_WHITE);
            printHighlighted(buf, 60);
            if (hit) { clr(C_GREEN); std::cout << "  <<< НАЙДЕНО"; clr(C_WHITE); }
            std::cout << "\n";

            if (hit) { found = i; break; }
        }

        if (found < 0) {
            clr(C_GREY);
            std::cout << "\n  ... не найдено в этом блоке, продолжаем...\n";
            clr(C_WHITE);
            Sleep(120);  // небольшая пауза чтобы блок был виден
        }
    }
    return found;
}

static int searchTask2(int n, int k)
{
    static char buf[4500];
    int found = -1;

    for (int base = 0; base < FIB_MAX && found < 0; base += BLOCK) {
        cls();
        printHeader();
        clr(C_YELLOW);
        std::cout << "  [ Задача 2 ]  Ищем первое F(i) с >= " << n
            << " группами по >= " << k << " нулей\n";
        std::cout << "  Проверяем F(" << base << ")..F("
            << (base + BLOCK - 1 < FIB_MAX ? base + BLOCK - 1 : FIB_MAX - 1)
            << "):\n\n";
        clr(C_WHITE);

        for (int i = base; i < base + BLOCK && i < FIB_MAX; i++) {
            big_to_string(i, buf);
            bool hit = has_n_groups(buf, n, k) != 0;

            if (hit) clr(C_GREEN); else clr(C_GREY);
            std::cout << "  F(" << i << ") = ";
            clr(C_WHITE);
            printHighlighted(buf, 60);
            if (hit) { clr(C_GREEN); std::cout << "  <<< НАЙДЕНО"; clr(C_WHITE); }
            std::cout << "\n";

            if (hit) { found = i; break; }
        }

        if (found < 0) {
            clr(C_GREY);
            std::cout << "\n  ... не найдено в этом блоке, продолжаем...\n";
            clr(C_WHITE);
            Sleep(120);
        }
    }
    return found;
}

static void printResult(int idx, const char* label)
{
    static char buf[4500];
    big_to_string(idx, buf);
    int len = (int)strlen(buf);

    std::cout << "\n";
    clr(C_GREEN);
    std::cout << "  +-- Результат " << label << " ";
    for (int i = 0; i < 40; i++) std::cout << '-';
    std::cout << "+\n";
    std::cout << "  | F(" << idx << "), цифр: " << len << "\n";
    std::cout << "  | ";
    clr(C_WHITE);
    printHighlighted(buf, 120);
    std::cout << "\n";
    clr(C_GREEN);
    std::cout << "  +";
    for (int i = 0; i < 54; i++) std::cout << '-';
    std::cout << "+\n\n";
    clr(C_WHITE);
}

// =========================================================================
// main
// =========================================================================
int main()
{
    SetConsoleOutputCP(1251);
    SetConsoleCP(1251);
    hCon = GetStdHandle(STD_OUTPUT_HANDLE);

    cls();
    printHeader();

    // Строим таблицу
    clr(C_YELLOW);
    std::cout << "  Строим таблицу F(0)..F(" << FIB_MAX - 1 << ")...  ";
    clr(C_WHITE);
    std::cout.flush();
    build_fib_table();
    clr(C_GREEN); std::cout << "OK\n\n"; clr(C_WHITE);

    // Проверка
    {
        static char buf[4500];
        const char* ref[] = {
            "0","1","1","2","3","5","8","13","21","34",
            "55","89","144","233","377","610"
        };
        bool ok = true;
        for (int i = 0; i <= 15; i++) {
            big_to_string(i, buf);
            if (strcmp(buf, ref[i]) != 0) { ok = false; break; }
        }
        if (ok) { clr(C_GREEN); std::cout << "  F(0)..F(15): OK\n\n"; clr(C_WHITE); }
        else { clr(C_RED);   std::cout << "  ОШИБКА в таблице!\n\n"; clr(C_WHITE); return 1; }
    }

    // ── Задача 1 ──────────────────────────────────────────────────────────
    clr(C_YELLOW); std::cout << "  [ Задача 1 ]  K нулей подряд\n"; clr(C_WHITE);
    int k = readInt("  Введите k: ");

    int res1 = searchTask1(k);

    cls();
    printHeader();
    if (res1 >= 0) {
        clr(C_GREEN);
        std::cout << "  Задача 1: найдено!\n";
        clr(C_WHITE);
        printResult(res1, "Задача 1");
    }
    else {
        clr(C_RED);
        std::cout << "  Задача 1: не найдено в F(0)..F(" << FIB_MAX - 1 << ").\n\n";
        clr(C_WHITE);
    }

    // Предложение запустить задачу 2
    clr(C_CYAN);
    std::cout << "  Запустить Задачу 2? (1=да / 0=нет): ";
    clr(C_WHITE);
    int choice = 0;
    std::cin >> choice;
    if (choice != 1) {
        clr(C_CYAN); std::cout << "\n  Нажмите Enter для выхода...\n"; clr(C_WHITE);
        std::cin.ignore(); std::cin.get();
        return 0;
    }

    // ── Задача 2 ──────────────────────────────────────────────────────────
    std::cout << "\n";
    clr(C_YELLOW); std::cout << "  [ Задача 2 ]  N групп по K нулей подряд\n"; clr(C_WHITE);
    int n = readInt("  Введите n (количество групп): ");
    k = readInt("  Введите k (нулей в группе):   ");

    int res2 = searchTask2(n, k);

    cls();
    printHeader();
    if (res2 >= 0) {
        clr(C_GREEN);
        std::cout << "  Задача 2: найдено!\n";
        clr(C_WHITE);
        printResult(res2, "Задача 2");
    }
    else {
        clr(C_RED);
        std::cout << "  Задача 2: не найдено в F(0)..F(" << FIB_MAX - 1 << ").\n\n";
        clr(C_WHITE);
    }

    clr(C_CYAN); std::cout << "  Нажмите Enter для выхода...\n"; clr(C_WHITE);
    std::cin.ignore(); std::cin.get();
    return 0;
}