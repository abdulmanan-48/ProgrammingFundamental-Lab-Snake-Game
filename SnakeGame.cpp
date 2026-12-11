#include <windows.h>
#include <conio.h>
#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <ctime>
#include <algorithm>

using namespace std;

// --- Constants & Types ---
const int WIDTH = 40;
const int HEIGHT = 20; // reduced for better console fit
const char CH_SNAKE_HEAD = 'O';
const char CH_SNAKE_TAIL = 'o';
const char CH_FRUIT = 'F';
const char CH_BONUS = 'B';
const char CH_BORDER = '#';
const char CH_OBSTACLE = '#';
const string HIGHSCORE_FILE = "highscore.txt";

enum Direction { STOP = 0, LEFT, RIGHT, UP, DOWN };
enum Difficulty { EASY = 1, MEDIUM = 2, HARD = 3 };
enum GameMode { CLASSIC = 1, WRAPPED = 2 };

// --- Global State (kept modular and reset per-game) ---
struct GameState
{
    bool gameOver = false;
    Direction dir = STOP;
    int headX = WIDTH / 2;
    int headY = HEIGHT / 2;
    vector<int> tailX;
    vector<int> tailY;
    int score = 0;
    int nTail = 0;
    int fruitX = -1, fruitY = -1;
    int bonusX = -1, bonusY = -1;
    bool bonusActive = false;
    DWORD bonusSpawnTick = 0;
    DWORD bonusDurationMs = 6000; // bonus visible for 6 seconds
    int normalFruitsEaten = 0;
    Difficulty difficulty = MEDIUM;
    GameMode mode = CLASSIC;
    vector<pair<int, int>> obstacles;
    bool paused = false;
};

struct HighScore
{
    string name;
    int score = 0;
};

// --- Console helpers ---
HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);

// Origin for centered game drawing (computed at runtime)
int gOriginX = 0;
int gOriginY = 0;

void setColor(WORD attr)
{
    SetConsoleTextAttribute(hConsole, attr);
}

void setCursorPos(int x, int y)
{
    COORD coord = { (SHORT)x, (SHORT)y };
    SetConsoleCursorPosition(hConsole, coord);
}

// Game-aware cursor setter that applies the computed origin so the board is centered
void gameSetCursorPos(int x, int y) 
{
    setCursorPos(gOriginX + x, gOriginY + y);
}

void hideCursor()
{
    CONSOLE_CURSOR_INFO info;
    info.dwSize = 100;
    info.bVisible = FALSE;
    SetConsoleCursorInfo(hConsole, &info);
}

// Compute the origin (top-left position) to center the game board + status area in the console window
void computeGameOrigin()
{
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    if (GetConsoleScreenBufferInfo(hConsole, &csbi))
    {
        int consoleWidth = csbi.srWindow.Right - csbi.srWindow.Left + 1;
        int consoleHeight = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;

        // Board width includes two border characters; height includes board + status/footer area (~8 lines)
        int totalWidth = WIDTH + 2;
        int totalHeight = HEIGHT + 8;

        gOriginX = max(0, (consoleWidth - totalWidth) / 2 + csbi.srWindow.Left);
        gOriginY = max(0, (consoleHeight - totalHeight) / 2 + csbi.srWindow.Top);
    }
    else
    {
        gOriginX = 0;
        gOriginY = 0;
    }
}

// --- File I/O for High Score ---
HighScore loadHighScore()
{
    HighScore hs;
    ifstream ifs(HIGHSCORE_FILE);
    if (ifs.is_open()) 
    {
        getline(ifs, hs.name);
        ifs >> hs.score;
        ifs.close();
    }
    return hs;
}

void saveHighScore(const HighScore& hs)
{
    ofstream ofs(HIGHSCORE_FILE, ios::trunc);
    if (ofs.is_open()) {
        ofs << hs.name << '\n' << hs.score << '\n';
        ofs.close();
    }
}

// --- Random helpers ---
int randInRange(int minv, int maxv) 
{
    return minv + (rand() % (maxv - minv + 1));
}

bool pointInVector(const vector<pair<int, int>>& vec, int x, int y)
{
    return find(vec.begin(), vec.end(), make_pair(x, y)) != vec.end();
}

bool pointOnSnake(const GameState& S, int x, int y)
{
    if (S.headX == x && S.headY == y) return true;
    for (int k = 0; k < S.nTail; ++k)
        if (S.tailX[k] == x && S.tailY[k] == y) return true;
    return false;
}

// --- Obstacles generation based on difficulty ---
void generateObstacles(GameState& S)
{
    S.obstacles.clear();
    int count = 0;
    if (S.difficulty == EASY) count = 3;
    else if (S.difficulty == MEDIUM) count = 7;
    else count = 12;

    // Place obstacles away from borders and center start area
    while ((int)S.obstacles.size() < count)
    {
        int ox = randInRange(2, WIDTH - 3);
        int oy = randInRange(2, HEIGHT - 3);
        if (ox == S.headX && oy == S.headY) continue;
        if (pointOnSnake(S, ox, oy)) continue;
        if (pointInVector(S.obstacles, ox, oy)) continue;
        S.obstacles.emplace_back(ox, oy);
    }
}

// --- Fruit placement ensuring not on snake, obstacles, or borders ---
void placeFruit(GameState& S) 
{
    int fx, fy;
    do 
    {
        fx = randInRange(1, WIDTH - 2);
        fy = randInRange(1, HEIGHT - 2);
    } while (pointOnSnake(S, fx, fy) || pointInVector(S.obstacles, fx, fy) || (fx == S.bonusX && fy == S.bonusY));
    S.fruitX = fx;
    S.fruitY = fy;
}

void placeBonus(GameState& S)
{
    int bx, by;
    int tries = 0;
    do 
    {
        bx = randInRange(1, WIDTH - 2);
        by = randInRange(1, HEIGHT - 2);
        ++tries;
        if (tries > 500) break; // fail-safe
    } while (pointOnSnake(S, bx, by) || pointInVector(S.obstacles, bx, by) || (bx == S.fruitX && by == S.fruitY));
    S.bonusX = bx;
    S.bonusY = by;
    S.bonusActive = true;
    S.bonusSpawnTick = GetTickCount();
}

// --- Initialization ---
void initializeGame(GameState& S) 
{
    S.gameOver = false;
    S.dir = STOP;
    S.headX = WIDTH / 2;
    S.headY = HEIGHT / 2;
    S.tailX.clear();
    S.tailY.clear();
    S.nTail = 0;
    S.score = 0;
    S.normalFruitsEaten = 0;
    S.bonusActive = false;
    S.bonusX = S.bonusY = -1;
    generateObstacles(S);
    placeFruit(S);
}

// --- Drawing ---
void drawFrameBorders() 
{
    // top border
    setColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY); // bright white
    for (int i = 0; i < WIDTH + 2; ++i) cout << CH_BORDER;
    cout << '\n';
    // middle & bottom drawn elsewhere
}

void drawGameBoard(const GameState& S)
{
    // Reset cursor to game origin to avoid flicker
    gameSetCursorPos(0, 0);

    // Top border
    setColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
    for (int i = 0; i < WIDTH + 2; ++i) cout << CH_BORDER;
    cout << '\n';

    for (int i = 0; i < HEIGHT; ++i)
    {
        // left border
        setColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
        cout << CH_BORDER;

        for (int j = 0; j < WIDTH; ++j)
        {
            // Determine what to print at j,i
            if (S.headX == j && S.headY == i) 
            {
                setColor(FOREGROUND_GREEN | FOREGROUND_INTENSITY); // head green
                cout << CH_SNAKE_HEAD;
            }
            else if (pointOnSnake(S, j, i)) 
            {
                // tail (but skip head which already handled)
                bool isTail = false;
                for (int t = 0; t < S.nTail; ++t) {
                    if (S.tailX[t] == j && S.tailY[t] == i)
                    {
                        isTail = true; break;
                    }
                }
                if (isTail)
                {
                    setColor(FOREGROUND_GREEN); // light green
                    cout << CH_SNAKE_TAIL;
                }
                else
                {
                    setColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE); // default
                    cout << ' ';
                }
            }
            else if (S.fruitX == j && S.fruitY == i) 
            {
                setColor(FOREGROUND_RED | FOREGROUND_INTENSITY); // bright red
                cout << CH_FRUIT;
            }
            else if (S.bonusActive && S.bonusX == j && S.bonusY == i)
            {
                setColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY); // yellow-ish
                cout << CH_BONUS;
            }
            else if (pointInVector(S.obstacles, j, i)) 
            {
                setColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE); // gray
                cout << CH_OBSTACLE;
            }
            else
            {
                setColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE); // default gray text
                cout << ' ';
            }
        }

        // right border
        setColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
        cout << CH_BORDER;
        cout << '\n';
    }

    // bottom border
    setColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
    for (int i = 0; i < WIDTH + 2; ++i) cout << CH_BORDER;
    cout << '\n';

    // Status line: Score, Mode, Difficulty, Controls hint
    setColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY);
    cout << "Score: " << S.score << "    ";
    cout << "Mode: " << (S.mode == CLASSIC ? "Classic" : "Wrapped") << "    ";
    cout << "Difficulty: " << (S.difficulty == EASY ? "Easy" : (S.difficulty == MEDIUM ? "Medium" : "Hard")) << "    ";
    cout << "Press P to pause. Press X to quit.\n";
    setColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    cout.flush();
}

// --- Input handling with prevention of self-reversal ---
void processInput(GameState& S) 
{
    if (!_kbhit()) return;
    int ch = _getch();
    // Some keys may return 0 or 224 first for special keys; ignore them
    if (ch == 0 || ch == 224)
    {
        int dummy = _getch(); (void)dummy; // consume
        return;
    }
    ch = toupper(ch);

    // Pause toggle
    if (ch == 'P')
    {
        S.paused = !S.paused;
        return;
    }

    // Quit
    if (ch == 'X') 
    {
        S.gameOver = true;
        return;
    }

    // Map to direction with self-reversal prevention
    Direction newDir = S.dir;
    if (ch == 'A') newDir = LEFT;
    else if (ch == 'D') newDir = RIGHT;
    else if (ch == 'W') newDir = UP;
    else if (ch == 'S') newDir = DOWN;
    else return;

    // Prevent immediate self-reversal
    if ((S.dir == LEFT && newDir == RIGHT) || (S.dir == RIGHT && newDir == LEFT) ||
        (S.dir == UP && newDir == DOWN) || (S.dir == DOWN && newDir == UP))
    {
        // ignore reversal
        return;
    }
    S.dir = newDir;
}

// --- Movement & Game logic ---
void moveSnake(GameState& S) 
{
    if (S.dir == STOP) return;

    // Save previous head position to shift tail
    int prevX = S.headX;
    int prevY = S.headY;

    if (S.nTail > 0)
    {
        if ((int)S.tailX.size() < S.nTail)
        {
            S.tailX.resize(S.nTail);
            S.tailY.resize(S.nTail);
        }
        S.tailX.insert(S.tailX.begin(), prevX);
        S.tailY.insert(S.tailY.begin(), prevY);
        if ((int)S.tailX.size() > S.nTail)
        {
            S.tailX.pop_back();
            S.tailY.pop_back();
        }
    }

    // Move head
    switch (S.dir)
    {
    case LEFT: S.headX--; break;
    case RIGHT: S.headX++; break;
    case UP: S.headY--; break;
    case DOWN: S.headY++; break;
    default: break;
    }

    // Handle walls depending on mode
    if (S.mode == CLASSIC)
    {
        if (S.headX < 0 || S.headX >= WIDTH || S.headY < 0 || S.headY >= HEIGHT) 
        {
            S.gameOver = true;
            return;
        }
    }
    else
    { // WRAPPED
        if (S.headX >= WIDTH) S.headX = 0;
        else if (S.headX < 0) S.headX = WIDTH - 1;
        if (S.headY >= HEIGHT) S.headY = 0;
        else if (S.headY < 0) S.headY = HEIGHT - 1;
    }

    // Collide with obstacles -> game over
    if (pointInVector(S.obstacles, S.headX, S.headY))
    {
        S.gameOver = true;
        return;
    }

    // Self-collision
    for (int k = 0; k < S.nTail; ++k) {
        if (S.tailX[k] == S.headX && S.tailY[k] == S.headY)
        {
            S.gameOver = true;
            return;
        }
    }

    // Eat fruit
    if (S.headX == S.fruitX && S.headY == S.fruitY)
    {
        S.score += 10;
        S.nTail++;
        // ensure tail vectors consistent
        S.tailX.push_back(prevX);
        S.tailY.push_back(prevY);
        S.normalFruitsEaten++;
        placeFruit(S);

        // Spawn bonus every 5 normal fruits
        if (S.normalFruitsEaten > 0 && S.normalFruitsEaten % 5 == 0)
        {
            placeBonus(S);
        }
    }

    // Bonus handling
    if (S.bonusActive)
    {
        DWORD now = GetTickCount();
        if (S.headX == S.bonusX && S.headY == S.bonusY)
        {
            S.score += 30; // bonus points, does not increase tail
            S.bonusActive = false;
            S.bonusX = S.bonusY = -1;
        }
        else if (now - S.bonusSpawnTick > S.bonusDurationMs)
        {
            // expire bonus
            S.bonusActive = false;
            S.bonusX = S.bonusY = -1;
        }
    }
}

// --- Simple countdown before starting ---
void countdown() 
{
    gameSetCursorPos(0, HEIGHT + 4);
    setColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY);
    for (int i = 3; i > 0; --i)
    {
        cout << "Starting in " << i << "   \r";
        Sleep(700);
    }
    cout << "Go!            \n";
    setColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
}

// --- Menus & UI ---
void showControls()
{
    gameSetCursorPos(0, HEIGHT + 5);
    setColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    cout << "Controls: W/A/S/D - Move | P - Pause/Resume | X - Quit\n";
}

Difficulty chooseDifficulty() 
{
    while (true)
    {
        gameSetCursorPos(0, HEIGHT + 6);
        cout << "Choose difficulty: (1) Easy  (2) Medium  (3) Hard : ";
        int c = _getch() - '0';
        cout << c << '\n';
        if (c >= 1 && c <= 3) return static_cast<Difficulty>(c);
    }
}

GameMode chooseMode() 
{
    while (true)
    {
        gameSetCursorPos(0, HEIGHT + 7);
        cout << "Choose mode: (1) Classic (walls kill)  (2) Wrapped (pass through walls): ";
        int c = _getch() - '0';
        cout << c << '\n';
        if (c == 1 || c == 2) return static_cast<GameMode>(c);
    }
}

void viewHighScore(const HighScore& hs)
{
    gameSetCursorPos(0, HEIGHT + 9);
    cout << "=== High Score ===\n";
    if (hs.name.empty()) cout << "No high score yet.\n";
    else cout << hs.name << " : " << hs.score << "\n";
    cout << "Press any key to return to menu...\n";
    _getch();
}

// --- Main menu loop ---
void mainMenu(HighScore& hs, GameState& S, string playerName) 
{
    while (true) {
        system("cls"); // initial clear for menu only
        hideCursor();
        setColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
        cout << "================ SNAKE GAME ================\n";
        setColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
        cout << "Player: " << playerName << "    High Score: ";
        if (hs.name.empty()) cout << "N/A\n";
        else cout << hs.name << " (" << hs.score << ")\n";
        cout << "1) Start Game\n2) Choose Difficulty & Mode\n3) View High Score\n4) Exit\n";
        cout << "Select option (1-4): ";
        int opt = _getch() - '0';
        cout << opt << "\n";

        if (opt == 1)
        {
            initializeGame(S);
            S.difficulty = S.difficulty; // keep chosen
            S.mode = S.mode;
            countdown();
            hideCursor();
            return;
        }
        else if (opt == 2)
        {
            S.difficulty = chooseDifficulty();
            S.mode = chooseMode();
            gameSetCursorPos(0, HEIGHT + 10);
            cout << "Settings updated. Press any key to continue...\n";
            _getch();
        }
        else if (opt == 3)
        {
            viewHighScore(hs);
        }
        else if (opt == 4)
        {
            exit(0);
        }
    }
}

// --- Game loop helper: compute sleep duration based on difficulty ---
int getSleepForDifficulty(Difficulty d)
{
    switch (d)
    {
    case EASY: return 120;
    case MEDIUM: return 70;
    case HARD: return 35;
    default: return 70;
    }
}

// --- Entry point ---
int main()
{
    srand((unsigned)time(nullptr));
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    hideCursor();
    HighScore hs = loadHighScore();
    GameState S;
    S.difficulty = MEDIUM;
    S.mode = CLASSIC;

    string playerName;
    cout << "Enter your name: ";
    getline(cin, playerName);
    if (playerName.empty()) playerName = "Player";

    while (true) 
    {
        mainMenu(hs, S, playerName);

        // Before drawing the game, compute origin to center it in the console window
        computeGameOrigin();

        // Game loop
        initializeGame(S);
        // Keep chosen difficulty & mode; they already set in S by menu
        int sleepMs = getSleepForDifficulty(S.difficulty);

        // Prepare console buffer: move cursor to board origin
        gameSetCursorPos(0, 0);

        while (!S.gameOver)
        {
            // Input
            processInput(S);

            if (S.paused) 
            {
                gameSetCursorPos(0, HEIGHT + 4);
                setColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY);
                cout << "Game Paused. Press P to resume.            ";
                Sleep(100);
                continue;
            }

            // Movement & logic
            moveSnake(S);

            // Draw
            drawGameBoard(S);
            showControls();

            // Sleep dependent on difficulty
            Sleep(sleepMs);
        }

        // Game Over
        gameSetCursorPos(0, HEIGHT + 5);
        setColor(FOREGROUND_RED | FOREGROUND_INTENSITY);
        cout << "\nGame Over! Final Score: " << S.score << "          \n";

        // High score check & update
        if (S.score > hs.score)
        {
            gameSetCursorPos(0, HEIGHT + 6);
            cout << "New high score! Enter name to record: ";
            string newName;
            getline(cin, newName);
            if (newName.empty()) newName = playerName;
            hs.name = newName;
            hs.score = S.score;
            saveHighScore(hs);
            cout << "High score saved.\n";
        }
        else
        {
            gameSetCursorPos(0, HEIGHT + 6);
            cout << "High score remains: " << (hs.name.empty() ? "N/A" : hs.name) << " (" << hs.score << ")\n";
        }

        gameSetCursorPos(0, HEIGHT + 8);
        cout << "Play again? (Y/N): ";
        char c = toupper(_getch());
        cout << c << '\n';
        if (c == 'Y') 
        {
            S.gameOver = false;
            S.dir = STOP;
            continue;
        }
        else 
        {
            gameSetCursorPos(0, HEIGHT + 9);
            cout << "Thanks for playing, " << playerName << "!\n";
            break;
        }
    }
    system("pause");
    return 0;
}