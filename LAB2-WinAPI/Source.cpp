#include <Windows.h>
#include <fstream>

using namespace std;

static const int DEFAULT_N = 3; // параметр n по умолчанию
static const int MAX_N = 50;    // максимальное n

// Структура для хранения состояния приложения
typedef struct {
    int n;              // число строк/столбцов
    int windowWidth;    // ширина окна
    int windowHeight;   // высота окна
    COLORREF bgColor;   // цвет фона
    COLORREF gridColor; // цвет сетки
} AppConfiguration;

// Структура для разделяемой памяти
typedef struct {
    int n;                          // число строк/столбцов (для синхронизации размеров)
    COLORREF bgColor;               // цвет фона
    COLORREF gridColor;             // цвет сетки
    int cellState[MAX_N][MAX_N];    // состояния клеток
} SharedData;

// Глобальные переменные
static AppConfiguration config = { 0 }; // состояние приложения
static SharedData* shared = nullptr;    // указатель на разделяемую память

static HANDLE hMapSync;                 // дескриптор отображения разделяемой памяти

// пользовательское сообщение для синхронизации
static UINT updateMsg = RegisterWindowMessage(L"Grid_UPDATE");

static const WCHAR configFileName[] = L"config.bin"; // имя файла конфигурации

// Методы считывания и записи
enum Method {
    MAP_METHOD,     // 0
    F_METHOD,       // 1
    FSTREAM_METHOD, // 2
    WINAPI_METHOD   // 3
};

// Переменные для методов считывания и записи
Method readMethod = WINAPI_METHOD;
Method writeMethod = WINAPI_METHOD;

// Прототипы функций загрузки и сохранения
bool LoadMAP();     bool SaveMAP();
bool LoadF();       bool SaveF();
bool LoadFSTREAM(); bool SaveFSTREAM();
bool LoadWINAPI();  bool SaveWINAPI();

// Загрузка настроек
void LoadConfig() {
    switch (readMethod) {
    case MAP_METHOD:     if (!LoadMAP()) return; break;
    case F_METHOD:       if (!LoadF()) return; break;
    case FSTREAM_METHOD: if (!LoadFSTREAM()) return; break;
    case WINAPI_METHOD:  if (!LoadWINAPI()) return; break;
    }
}

// Сохранение настроек
void SaveConfig() {
    switch (writeMethod) {
    case MAP_METHOD:     SaveMAP(); break;
    case F_METHOD:       SaveF(); break;
    case FSTREAM_METHOD: SaveFSTREAM(); break;
    case WINAPI_METHOD:  SaveWINAPI(); break;
    }
}

bool LoadMAP() {
    // создаем дескриптор для файла
    HANDLE hFile = CreateFile(
        configFileName, 
        GENERIC_READ, 
        FILE_SHARE_READ, 
        NULL, 
        OPEN_EXISTING, 
        FILE_ATTRIBUTE_NORMAL, 
        NULL
    );

    if (hFile == INVALID_HANDLE_VALUE)
        return false;

    // создаем объект-отображение
    HANDLE hMap = CreateFileMapping(
        hFile,
        NULL,
        PAGE_READONLY,
        0,
        sizeof(AppConfiguration),
        NULL
    );

    if (hMap == NULL) {
        CloseHandle(hFile);
        return false;
    }

    // отображаем файл в памяти
    AppConfiguration* data = static_cast<AppConfiguration*>(
        MapViewOfFile(
            hMap,
            FILE_MAP_READ,
            0,
            0,
            sizeof(AppConfiguration)
        ));

    if (data == NULL) {
        CloseHandle(hMap);
        CloseHandle(hFile);
        return false;
    }

    // считываем данные из области памяти в конфиг
    config = *data;

    // отменяем отображение, закрываем дескрипторы
    UnmapViewOfFile(data);
    CloseHandle(hMap);
    CloseHandle(hFile);
    return true;
}

// сохранение с помощью отображения
bool SaveMAP() {
    // дескриптор файла
    HANDLE hFile = CreateFile(
        configFileName, 
        GENERIC_READ | GENERIC_WRITE,
        0, 
        NULL, 
        CREATE_ALWAYS, 
        PAGE_READWRITE, 
        NULL
    );

    if (hFile == INVALID_HANDLE_VALUE)
        return false;

    // отображение файла в памяти
    HANDLE hMap = CreateFileMapping(
        hFile,
        NULL,
        PAGE_READWRITE,
        0,
        sizeof(AppConfiguration),
        NULL
    );

    if (hMap == NULL) {
        CloseHandle(hFile);
        return false;
    }

    // отображаем файл в памяти
    AppConfiguration* data = static_cast<AppConfiguration*>(
        MapViewOfFile(
            hMap,
            FILE_MAP_ALL_ACCESS,
            0, 0,
            sizeof(AppConfiguration)));

    if (data == NULL) {
        CloseHandle(hMap);
        CloseHandle(hFile);
        return false;
    }

    // записываем конфиг в память
    *data = config;

    // отменяем отображение, закрываем дескрипторы
    UnmapViewOfFile(data);
    CloseHandle(hMap);
    CloseHandle(hFile);
    return true;
}

// загрузка с помощью файловых переменных
bool LoadF() {
    // инициализируем файловую переменную
    FILE* f = nullptr;

    // открываем файл в режиме чтения
    if ( _wfopen_s(&f, configFileName, L"rb") != 0 || f == NULL )
        return false;
    
    // считываем данные в конфиг
    bool result = fread(&config, sizeof(AppConfiguration), 1, f) == 1;
    // закрываем 
    fclose(f);
    return result;
}

// сохранение с помощью файловых переменных
bool SaveF() {
    // инициализация
    FILE* f = nullptr;

    // открытие
    if (_wfopen_s(&f, configFileName, L"wb") != 0 || f == NULL)
        return false;

    // запись
    bool result = fwrite(&config, sizeof(AppConfiguration), 1, f) == 1;
    // закрытие
    fclose(f);
    return result;
}

// загрузка с помощью потока ввода
bool LoadFSTREAM() {
    // инициализация
    ifstream file;
    // открытие
    file.open(configFileName, ios::binary);

    if (!file)
        return false;
    // чтение
    file.read((char*)&config, sizeof(AppConfiguration));
    file.close();
    return true;
}

// сохранение с помощью потока вывода
bool SaveFSTREAM() {
    // инициализация
    ofstream file;
    // открытие
    file.open(configFileName, ios::binary);

    if (!file)
        return false;

    // запись
    file.write((char*)&config, sizeof(AppConfiguration));
    // закрытие
    file.close();
    return true;
}

// загрузка с помощью файловых функций WinAPI
bool LoadWINAPI() {
    // дескриптор файла
    HANDLE hFile = CreateFile(
        configFileName,
        GENERIC_READ,
        FILE_SHARE_READ,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (hFile == INVALID_HANDLE_VALUE)
        return false;

    DWORD read;
    // чтение
    bool res = ReadFile(hFile, &config, sizeof(AppConfiguration), &read, NULL)
        && (read == sizeof(AppConfiguration));

    // закрытие дескриптора
    CloseHandle(hFile);
    return res;
}

// сохранение с помощью файловых функций WinAPI
bool SaveWINAPI() {
    // дескриптор файла
    HANDLE hFile = CreateFile(
        configFileName,
        GENERIC_WRITE,
        0,
        NULL,
        CREATE_ALWAYS,
        PAGE_READWRITE,
        NULL
    );

    if (hFile == INVALID_HANDLE_VALUE) {
        MessageBoxW(NULL, L"Ошибка создания файла", L"Ошибка", MB_ICONERROR);
        return false;
    }
        
    // запись
    DWORD save;
    bool res = WriteFile(hFile, &config, sizeof(AppConfiguration), &save, NULL)
        && (save == sizeof(AppConfiguration));

    // закрытие дескриптора
    CloseHandle(hFile);
    return res;
}

// Обработка командной строки
void ParseCommandLine(int argc, LPWSTR* argv) {
    for (int i = 1; i < argc; i++) {
        // метод чтения
        if (wcscmp(argv[i], L"-r") == 0 && (i + 1 < argc)) {
            // получаем аргумент
            int method = _wtoi(argv[++i]);

            // проверяем на ограничения
            if (method < 0 || method > 3) {
                // сообщаем об ошибке
                MessageBox(NULL,
                    L"Некорректный метод чтения. Используется стандартный WinAPI метод.",
                    L"Ошибка аргумента (Возможные значения: 0-3)",
                    MB_ICONWARNING);
            }
            else
                // присваиваем значение
                readMethod = static_cast<Method>(method);
        }
        // метод записи
        else if (wcscmp(argv[i], L"-w") == 0 && (i + 1 < argc)) {
            // получаем аргумент
            int method = _wtoi(argv[++i]);

            // проверка на ограничения
            if (method < 0 || method > 3) {
                // сообщаем об ошибке
                MessageBox(NULL,
                    L"Некорректный метод записи. Используется стандартный WinAPI метод.",
                    L"Ошибка аргумента (Возможные значения: 0-3)",
                    MB_ICONWARNING);
            }
            else
                // считываем метод
                writeMethod = static_cast<Method>(method);
        }
        // количество клеток
        else if (wcscmp(argv[i], L"-n") == 0 && (i + 1 < argc)) {
            int argn = _wtoi(argv[++i]);
            if (argn <= 0 || argn > MAX_N) {
                MessageBox(NULL,
                    L"Некорректное количество клеток. Используется значение по-умолчанию: 3",
                    L"Ошибка аргумента (Возможные значения: 1-50)",
                    MB_ICONWARNING);
                config.n = DEFAULT_N;
            }
            else
                config.n = argn;
        }
    }
}

// отрисовка сетки
void DrawGrid(HDC hdc, HWND hWnd) {
    // считываем размеры окна
    RECT rc;
    GetClientRect(hWnd, &rc);

    // перо для рисования сетки
    HPEN hPen = CreatePen(PS_SOLID, 1, shared->gridColor);
    SelectObject(hdc, hPen);

    // вычисляем размеры ячейки
    int cellWidth = rc.right / config.n;
    int cellHeight = rc.bottom / config.n;

    // вертикальные линии
    for (int i = 1; i < config.n; i++) {
        MoveToEx(hdc, i * cellWidth, 0, NULL);  // начало
        LineTo(hdc, i * cellWidth, rc.bottom);  // конец
    }

    // горизонтальные линии
    for (int i = 1; i < config.n; i++) {
        MoveToEx(hdc, 0, i * cellHeight, NULL); // начало
        LineTo(hdc, rc.right, i * cellHeight);  // конец
    }

    // удаляем из памяти перо
    DeleteObject(hPen);
}

// рисование фигуры в нужной клетке
void DrawFigure(HDC hdc, int row, int col, int type, HWND hWnd) {
    // размеры окна
    RECT rc;
    GetClientRect(hWnd, &rc);

    // размеры ячейки
    int cellWidth = rc.right / config.n;
    int cellHeight = rc.bottom / config.n;

    // координаты углов
    int left = col * cellWidth;
    int top = row * cellHeight;
    int right = left + cellWidth;
    int bottom = top + cellHeight;

    // инициализируем перо
    HPEN hPen;
    // толщина пера
    int thickness = 5;
    if (type == 1) {
        // создаем перо
        hPen = CreatePen(PS_SOLID, thickness, RGB(255, 255, 255));
        SelectObject(hdc, hPen);
        // рисуем эллипс с отступами
        Ellipse(hdc, left + thickness, top + thickness, right - thickness, bottom - thickness);
    }
    else {
        hPen = CreatePen(PS_SOLID, thickness, RGB(0, 0, 0));
        SelectObject(hdc, hPen);

        // рисуем крест
        MoveToEx(hdc, left + thickness, top + thickness, NULL); // ЛВ - начало
        LineTo(hdc, right - thickness, bottom - thickness);     // ПН - конец
        MoveToEx(hdc, right - thickness, top + thickness, NULL);// ПВ - начало
        LineTo(hdc, left + thickness, bottom - thickness);      // ЛН - конец
    }
    // удаляем перо
    DeleteObject(hPen);
}

// процедура окна
LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
    // обработка сообщения для синхронизации
    if (message == updateMsg) {
        InvalidateRect(hWnd, NULL, TRUE);
        return 0;
    }

    switch (message) {
    case WM_CREATE: {

        // создание разделяемой памяти
        hMapSync = CreateFileMapping(
            INVALID_HANDLE_VALUE,   // не привязана к конкретному файлу
            NULL,
            PAGE_READWRITE,
            0,
            sizeof(SharedData),
            L"SharedMemory"         // имя отображения
        );

        // если не создалась
        if (hMapSync == NULL) {
            MessageBox(NULL,
                L"Не удалось создать объект отображения файла",
                L"Ошибка",
                MB_ICONERROR);
            return -1;
        }

        //проверка на первый экземпляр
        bool first = (GetLastError() != ERROR_ALREADY_EXISTS);

        // отображение памяти
        shared = static_cast<SharedData*>(MapViewOfFile(
            hMapSync,
            FILE_MAP_ALL_ACCESS,
            0,
            0,
            sizeof(SharedData)
        ));

        // если не отобразилось
        if (shared == NULL) {
            MessageBox(NULL,
                L"Не удалось отобразить файл в память",
                L"Ошибка",
                MB_ICONERROR);
            CloseHandle(hMapSync);
            return -1;
        }

        // инициализация или загрузка данных
        if (first) { // если это первый экземпляр
            // записываем его параметры в разделяемая память для других экземпляров
            shared->n = config.n;
            shared->bgColor = config.bgColor;
            shared->gridColor = config.gridColor;
            ZeroMemory(shared->cellState, sizeof(shared->cellState));    // обнуляем данные, чтобы не было случайных 
        }
        else {  // если не первый
            // в конфиг записываем все значения из разделяемой памяти
            config.n = shared->n;
            config.bgColor = shared->bgColor;
            config.gridColor = shared->gridColor;
        }

        InvalidateRect(hWnd, NULL, TRUE);   // обновляем
        break;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);

        // отрисовываем сетку
        DrawGrid(hdc, hWnd);

        // отрисовываем фигуры
        for (int i = 0; i < config.n; i++) {
            for (int j = 0; j < config.n; j++) {
                if (shared->cellState[i][j] != 0) {
                    DrawFigure(hdc, i, j, shared->cellState[i][j], hWnd);
                }
            }
        }
        EndPaint(hWnd, &ps);
        break;
    }
    // нажатие ЛКМ
    case WM_LBUTTONDOWN: {
        if (shared) {
            int x = LOWORD(lParam);
            int y = HIWORD(lParam);
            RECT rc;
            GetClientRect(hWnd, &rc);
            int col = x / (rc.right / shared->n);
            int row = y / (rc.bottom / shared->n);
            if (row < shared->n && col < shared->n && shared->cellState[row][col] == 0) {
                shared->cellState[row][col] = 1; // Круг
                PostMessage(HWND_BROADCAST, updateMsg, 0, 0);
                InvalidateRect(hWnd, NULL, TRUE);
            }
        }
        break;
    }
    // нажатие ПКМ
    case WM_RBUTTONDOWN: {
        if (shared) {
            int x = LOWORD(lParam);
            int y = HIWORD(lParam);
            RECT rc;
            GetClientRect(hWnd, &rc);
            int col = x / (rc.right / shared->n);
            int row = y / (rc.bottom / shared->n);
            if (row < shared->n && col < shared->n && shared->cellState[row][col] == 0) {
                shared->cellState[row][col] = 2; // Крест
                PostMessage(HWND_BROADCAST, updateMsg, 0, 0);
                InvalidateRect(hWnd, NULL, TRUE);
            }
        }
        break;
    }
    // нажатие клавиш
    case WM_KEYDOWN: {
        if (wParam == VK_ESCAPE || (wParam == 'Q' && (GetKeyState(VK_CONTROL) < 0))) {
            DestroyWindow(hWnd);
        }
        else if (wParam == VK_RETURN && shared) {
            shared->bgColor = RGB(rand() % 256, rand() % 256, rand() % 256);
            // создаем новую кисть
            HBRUSH hBrush = CreateSolidBrush(shared->bgColor);
            // удаляем старую
            HBRUSH hOldBrush = (HBRUSH)SetClassLongPtr(hWnd, GCLP_HBRBACKGROUND, (LONG_PTR)hBrush);
            if (hOldBrush) DeleteObject(hOldBrush);
            // обновляем
            //InvalidateRect(hWnd, NULL, TRUE);
            PostMessage(HWND_BROADCAST, updateMsg, 0, 0);
        }
        else if (wParam == 'C' && (GetKeyState(VK_SHIFT) < 0)) {
            ShellExecute(NULL, L"open", L"notepad.exe", NULL, NULL, SW_SHOWNORMAL);
        }
        break;
    }
    // изменение размеров окна
    case WM_SIZE: {
        RECT rc;
        GetClientRect(hWnd, &rc);
        config.windowWidth = rc.right;
        config.windowHeight = rc.bottom;
        InvalidateRect(hWnd, NULL, TRUE);
        break;
    }
    // прокрутка колеса
    case WM_MOUSEWHEEL: {
        if (shared) {
            int d = GET_WHEEL_DELTA_WPARAM(wParam);
            int step = d > 0 ? 5 : -5;
            int r = GetRValue(shared->gridColor);
            r = max(0, min(255, r + step));
            /*config.gridColor = RGB(
                max(0, min(255, GetRValue(config.gridColor) + step)),
                0,
                0
            );*/
            shared->gridColor = RGB(r, 0, 0);
            config.gridColor = shared->gridColor;
            InvalidateRect(hWnd, NULL, TRUE);
            PostMessage(HWND_BROADCAST, updateMsg, 0, 0);
        }
        break;
    }
    // очистка фона
    case WM_ERASEBKGND: {
        // получаем дескриптор
        HDC hdc = (HDC)wParam;
        RECT rc;
        // записываем рабочее пространство окна в rc
        GetClientRect(hWnd, &rc);
        // создаем кисть из цвета в разделяемой памяти
        HBRUSH hBrush = CreateSolidBrush(shared->bgColor);
        // заполняем фон
        FillRect(hdc, &rc, hBrush);
        // удаляем кисть
        DeleteObject(hBrush);
        // указываем, что фон обработан
        return 1;
    }
                      // закрытие окна
    case WM_DESTROY: {
        // если есть разделяемая память
        if (shared) {
            // записываем все в конфиг
            config.n = shared->n;
            config.bgColor = shared->bgColor;
            config.gridColor = shared->gridColor;
            SaveConfig();
            UnmapViewOfFile(shared);
            // обнуляем разделяемую память
            shared = nullptr;
        }
        CloseHandle(hMapSync);
        PostQuitMessage(0);
        break;
    }
    default:
        return DefWindowProc(hWnd, message, wParam, lParam);
    }
    return 0;
}

// точка входа в программу
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    // инициализация рандома
    srand((unsigned int)time(NULL));

    // состояние по умолчанию
    config.n = DEFAULT_N;               // число клеток
    config.windowWidth = 320;           // ширина
    config.windowHeight = 240;          // высота
    config.bgColor = RGB(0, 0, 255);    // синий фон
    config.gridColor = RGB(255, 0, 0);  // красная сетка
    
    // загрузка конфига
    LoadConfig();

    int argc;
    // считываем командную строку
    LPWSTR* argv = CommandLineToArgvW(GetCommandLine(), &argc);
    if (argc > 0) {
        ParseCommandLine(argc, argv);
        SaveConfig();
    }
    LocalFree(argv);

    // регистрация класса окна
    WNDCLASS wc = { sizeof(WNDCLASS) };
    wc.hIcon = LoadIcon(NULL, IDI_ASTERISK);    // иконка
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);   // курсор
    wc.hInstance = hInstance;                   // дескриптор приложения
    wc.hbrBackground = NULL;                    // цвет фона
    wc.lpfnWndProc = WndProc;                   // процедура окна
    wc.lpszClassName = L"MainWndClass";         // имя класса

    // регистрация
    if (!RegisterClass(&wc)) {
        MessageBox(NULL, L"Ошибка регистрации окна!", L"Ошибка", MB_ICONERROR);
        return -1;
    }

    // расчет размеров окна
    RECT rc = { 0, 0, config.windowWidth, config.windowHeight };
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);

    // создание окна
    HWND hWnd = CreateWindow(
        L"MainWndClass",        // имя класса
        L"TIC TAC TOE",         // заголовок
        WS_OVERLAPPEDWINDOW,    // стиль
        CW_USEDEFAULT,          // координата х начала
        CW_USEDEFAULT,          // координата у начала
        rc.right - rc.left,     // ширина
        rc.bottom - rc.top,     // высота
        NULL,                   // родительское окно
        NULL,                   // меню
        hInstance,              // дескриптор
        NULL                    // прочие параметры
    );

    // проверка
    if (!hWnd) return -1;

    // отображение
    ShowWindow(hWnd, nCmdShow);
    UpdateWindow(hWnd);

    // обработка сообщения
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return 0;
}