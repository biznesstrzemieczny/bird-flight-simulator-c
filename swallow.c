/* Some fragments of the code were based on the demo game Bird flight made by dr hab. inz. Michal Malafiejski*/
#include <stdio.h>   // Standard input/output (printf, fprintf)
#include <stdlib.h>  // Standard library rand(), atoi(value)
#include <time.h>    // Time library time(NULL)
#include <math.h>    // math library sqrtf()
#include <string.h>  // String operations strcmp
#include <ncurses.h> // Text-based UI library

// Keyboard controls
#define QUIT 'q'           // Quit the game
#define INCREASE_SPEED 'p' // Increase speed
#define DECREASE_SPEED 'o' // Decrease speed
#define UP 'w'             // Move up
#define DOWN 's'           // Move down
#define LEFT 'a'           // Move left
#define RIGHT 'd'          // Move right
#define SPAWN_ALBATROS 'i' // Spawn taxi albatros

// Color pair identifiers (used with ncurses color system)
#define SWALLOW_COLOR 1   // Swallow bird color
#define STAR_COLOR 2      // Star color
#define HUNTER_COLOR 3    // Hunter color
#define ALBATROS_COLOR 4  // Albatros taxi color
#define ALBATROS_COLOR2 5 // Albatros taxi color if occupied
#define FOG_COLOR 6       // Fog color

// Window dimensions and position
#define STATS_ROWS 4 // Stats window height (rows)
#define BORDER 1     // Width of border
#define OFFY 0       // pos Y used to simplify calc, helps avoid magic numbers
#define OFFX 0       // pos X used to simplify calc, helps avoid magic numbers

// SWALLOW
#define SWALLOW_W 3 // Swallow width
#define SWALLOW_H 1 // Swallow height

// STARS
#define MAX_STARS 200    // Max number of stars
#define STAR_MIN_SPEED 1 // Star minimum speed
#define STAR_MAX_SPEED 3 // Star maximum speed

// HUNTERS
#define MAX_OF_HUNTERS 1  // Max number of hunters
#define HUNTER_TYPES 5    // 5 different types of hunters
#define HUNTER_PAUSE 2000 // 2 seconds of pause

// TIME & FILE
#define FRAME_MS 50
#define BLINK_MS 300        // 0.3 seconds between every blink of a star
#define FLIP_MS 400         // 0.4 seconds between every wings flip of a swallow
#define PAUSE_MS 6000       // max 6 seconds of flying before stopping and dashing (HUNTERS)
#define WIND_CHANGE_MS 6000 // 6 seconds before wind changes
#define FOG_PERIOD_MS 8000  // 8 seconds before fog gets closer
#define MAX_LINE 200        // max length of a line in config file
#define TOP_N 5             // number of top scores displayed in ranking on end screen
#define MAX_RANKS 100       // max number of rankings in ranking file

// FOG
#define FOG_MIN_SPACE 20 // Min. play space left by fog
#define FOG_WIDTH 2      // Fog width

// ---------------- STRUCTURES --------------------

// GAME STATS structure — global game state

typedef struct
{
    char name[32];       // player name
    int level;           // current level number
    int stars_collected; // number of stars collected this level
    int stars_needed;    // stars required to finish the level
    int time_left;       // seconds left in the level
    int lives;           // current lives
    int speed;           // player movement speed
    int stars_used;      // number of spawned stars on the map
    int hunters_used;    // number of spawned hunters on the map
    int safe_time;       // ms of invulnerability after a hit
    int albatros_active; // 1 when the albatross is on the map
    int albatros_used;   // 1 after swallow is being carried by the albatros

    // config
    int num_of_stars;        // maximum number of stars on the map
    int hunter_types[3];     // three hunter types used
    int min_speed;           // min. swallow speed
    int max_speed;           // max swallow speed
    int hunter_speed;        // speed of hunters
    int hunter_bounces;      // min. starting number of bounces
    int time_limit;          // level time limit (in seconds)
    int star_spawn_ms;       // star spawns (ms)
    int hunter_spawn_ms;     // hunter spawns (ms)
    int damage;              // lives lost when hunter hits the swallow
    int protection_time;     // inuvlnerability duration after hit (ms)
    int score;               // player score
    int star_scoring_weight; // star * weight - score calc
    int PLAY_COLS;           // game width
    int PLAY_ROWS;           // game height
    int seed;                // seed

} GameStats;

// SWALLOW structure — the player bird.

typedef struct
{
    float x;                            // current position x
    float y;                            // current position y
    float dx;                           // direction vector x
    float dy;                           // direction vector y
    char swallow_shape[SWALLOW_W];      // ASCII sprite used to draw the bird (SWALLOW_W = width)
    char swallow_shape_flip[SWALLOW_W]; // ACII sprite used to represent the flip of wings

} Swallow;

// STAR structure

typedef struct
{
    int x;       // current position x
    float y;     // current position y
    char symbol; // char used to draw the star ('*')
    float speed; // fall speed
} Star;

// HUNTER structure — an enemy that chases the swallow.

typedef struct
{
    float x;     // current position x
    float y;     // current position y
    float vx;    // velocity x
    float vy;    // velocity y
    int width;   // depends on type
    int height;  // depends on type
    float speed; // movement speed
    int bounces; // bounces left before despawn
    int type;    // shape (0-4) which sets width, height and drawing
    int heading; // if heading to swallow
    int pause;   // timer controlling dashing

} Hunter;

// ALBATROS structure — the friendly taxi bird.

typedef struct
{
    int x;      // current position x
    float y;    // current position y
    int dx;     // dx, dy - direction (dx = 1, dy = 0 to fly right)
    int dy;     // dx, dy - direction (dx = 1, dy = 0 to fly right)
    int height; // height - sprite height
    int width;  // width - sprite width in cells
    int speed;  // speed - movement speed

} Albatros;

// WIND structure — wind state.

typedef struct
{
    int dx;         // direction x
    int dy;         // direction y
    float bonus;    // speed bonus added to swallow
    char direction; // signature displayed in HUD
} Wind;

// FOG structure — fog state.

typedef struct
{
    int left;  // number of fog columns from the left border
    int right; // number of fog columns from the right border
    int width; // number of columns added on each fog move
} Fog;

// TIMERS structure — timers in ms.

typedef struct
{
    int acc_ms;                   // countdown timer
    int star_ms;                  // star spawn timer
    int hunter_ms;                // hunter spawn timer
    int flip_ms;                  // swallow sprite flip timer
    int blink_ms;                 // star blink timer
    int wind_ms;                  // wind change timer
    int fog_ms;                   // fog change timer
    int pause_ms[MAX_OF_HUNTERS]; // individual timer for hunters to apply pause
} Timers;

// ---------------- FILES --------------------

void set_up_config(GameStats *s, char *key, char *value)
{
    int v = atoi(value);

    if (strcmp(key, "STARS") == 0)
    {
        s->num_of_stars = v;
        if (s->num_of_stars > MAX_STARS)
        {
            s->num_of_stars = MAX_STARS;
        }
    }
    else if (strcmp(key, "PLAY_COLS") == 0)
    {
        s->PLAY_COLS = v;
    }
    else if (strcmp(key, "PLAY_ROWS") == 0)
    {
        s->PLAY_ROWS = v;
    }
    else if (strcmp(key, "SCORING_W") == 0)
    {
        s->star_scoring_weight = v;
    }
    else if (strcmp(key, "H_T1") == 0)
    {
        s->hunter_types[0] = v;
    }
    else if (strcmp(key, "H_T2") == 0)
    {
        s->hunter_types[1] = v;
    }
    else if (strcmp(key, "H_T3") == 0)
    {
        s->hunter_types[2] = v;
    }
    else if (strcmp(key, "MIN_SPEED") == 0)
    {
        s->min_speed = v;
    }
    else if (strcmp(key, "MAX_SPEED") == 0)
    {
        s->max_speed = v;
    }
    else if (strcmp(key, "HUNTER_SPEED") == 0)
    {
        s->hunter_speed = v;
    }
    else if (strcmp(key, "HUNTER_BOUNCES") == 0)
    {
        s->hunter_bounces = v;
    }
    else if (strcmp(key, "TIME_LIMIT") == 0)
    {
        s->time_limit = v;
    }
    else if (strcmp(key, "STAR_SPAWN_MS") == 0)
    {
        s->star_spawn_ms = v;
    }
    else if (strcmp(key, "HUNTER_SPAWN_MS") == 0)
    {
        s->hunter_spawn_ms = v;
    }
    else if (strcmp(key, "HUNTER_DMG") == 0)
    {
        s->damage = v;
    }
    else if (strcmp(key, "PROTECTION_TIME") == 0)
    {
        s->protection_time = v;
    }
    else if (strcmp(key, "SEED") == 0)
    {
        s->seed = v;
    }
}

void loadConfig(GameStats *s, const char *config_file)
{
    FILE *file = fopen(config_file, "r");

    if (!file)
    {
        return;
    }

    char line[MAX_LINE];

    while (fgets(line, sizeof(line), file))
    {
        char key[MAX_LINE], value[MAX_LINE];
        if (sscanf(line, "%[^=]=%s", key, value) == 2) // read as key & value (key before "=", value after)
        {
            set_up_config(s, key, value);
        }
    }
    if (s->seed == 0) // if seed == 0, randomize
    {
        s->seed = time(NULL);
    }
    s->speed = s->min_speed; // set speed to min. speed
    s->time_left = s->time_limit;
    fclose(file);
}

int sort_ranking(const char *ranking_file, int scores[])
{
    FILE *file = fopen(ranking_file, "r");

    if (!file)
    {
        return 0;
    }

    int count = 0;

    while (count < MAX_RANKS)
    {
        int score;

        int items_read = fscanf(file, "NAME: %*s SCORE: %d", &score);

        if (items_read != 1) // fail to read -> break
        {
            break;
        }

        scores[count] = score; // add score to array of scores
        count++;

        int c;
        while (1)
        {
            c = fgetc(file);
            if (c == '\n' || c == EOF)
            {
                break;
            }
        }
    }
    fclose(file);

    for (int i = 0; i < count - 1; ++i) // sort scores descending
    {
        for (int j = 0; j < count - i - 1; ++j)
        {
            if (scores[j] < scores[j + 1])
            {
                int temp = scores[j];
                scores[j] = scores[j + 1];
                scores[j + 1] = temp;
            }
        }
    }

    return count; // return number of items read
}

void save_ranking(GameStats *stats, char *file)
{
    FILE *ranking_file = fopen(file, "a"); // open file in mode 'a' (editing and adding lines)
    if (ranking_file == NULL)
    {
        printf("Nie mozna otworzyc pliku z rankingem\n");
        return;
    }
    // add name and score to file
    fprintf(ranking_file, "NAME: %s  SCORE: %d POINTS\n", stats->name, stats->score);

    // close file
    fclose(ranking_file);
}

// ---------------- START NCURSES --------------------

WINDOW *Start(void)
{
    WINDOW *win;

    if ((win = initscr()) == NULL)
    {
        fprintf(stderr, "Error initializing ncurses.\n");
        exit(EXIT_FAILURE);
    }

    // Initialize color system
    start_color();

    // Define color pairs: init_pair(ID, FOREGROUND, BACKGROUND)
    init_pair(SWALLOW_COLOR, COLOR_WHITE, COLOR_BLUE);
    init_pair(STAR_COLOR, COLOR_WHITE, COLOR_YELLOW);
    init_pair(HUNTER_COLOR, COLOR_WHITE, COLOR_RED);
    init_pair(ALBATROS_COLOR, COLOR_WHITE, COLOR_GREEN);
    init_pair(ALBATROS_COLOR2, COLOR_WHITE, COLOR_CYAN);
    init_pair(FOG_COLOR, COLOR_WHITE, COLOR_WHITE);

    cbreak();             // keys read immediately
    noecho();             // dont echo typed characters to screen
    curs_set(0);          // make cursor invisible
    keypad(stdscr, TRUE); // enable key input
    refresh();
    return win;
}

WINDOW *create_window(int rows, int cols, int posY, int posX)
{
    WINDOW *win = newwin(rows, cols, posY, posX); // creates window based on parameters (x, y, posY, posX)
    wrefresh(win);
    return win;
}

void start_screen(WINDOW *window, GameStats *stats)
{
    werase(window);
    box(window, 0, 0);

    mvwprintw(window, 2, 3, "SWALLOW - PROJECT 1");
    mvwprintw(window, 4, 3, "Podaj imie (ENTER ABY ZATWIERDZIC):");

    echo();      // display keys on screen
    curs_set(1); // turn on the cursor
    wmove(window, 5, 3);
    wgetnstr(window, stats->name, sizeof(stats->name) - 1); // place to write down a player's name
    noecho();                                               // disable displaying keys on screen
    curs_set(0);                                            // disable cursor

    mvwprintw(window, 7, 3, "Nacisnij [ENTER], aby zaczac...");
    wtimeout(window, -1);
    wrefresh(window);
    int ch;
    while (1)
    {
        ch = getch();
        if (ch == '\n')
            break;
    }
}

void end_screen(WINDOW *window, GameStats *stats)
{
    werase(window);
    box(window, 0, 0);
    mvwprintw(window, 2, 3, "THANKS FOR PLAYING");
    mvwprintw(window, 3, 3, "SWALLOW - PROJECT 1");

    int scores[MAX_RANKS];
    int count = sort_ranking("ranking.txt", scores);

    mvwprintw(window, 5, 3, "NAME: %s", stats->name);
    mvwprintw(window, 6, 3, "SCORE: %d", stats->score);

    mvwprintw(window, 8, 3, "TOP: %d SCORES:", TOP_N);

    if (count == 0)
    {
        mvwprintw(window, 9, 3, "Brak zapisanych wynikow");
    }
    else
    {
        int length;
        if (count < TOP_N) // if count of scores in file is lower than TOP N, then display only these scores
        {
            length = count;
        }
        else
        {
            length = TOP_N;
        }
        for (int i = 0; i < length; i++)
        {
            mvwprintw(window, 9 + i, 3, "%d. %d", i + 1, scores[i]);
        }
    }

    mvwprintw(window, 11 + TOP_N, 3, "NACISNIJ ENTER ABY WYJSC");

    wrefresh(window);
    int ch;
    while (1) // leave on Enter
    {
        ch = getch();
        if (ch == '\n')
            break;
    }
}

void close_windows(WINDOW *game_stats_hud, WINDOW *game_window)
{
    // delete windows
    delwin(game_stats_hud);
    delwin(game_window);
    endwin();
}

// ---------------- TIMERS --------------------

int countdown(GameStats *stats, int *acc_ms)
{
    *acc_ms += FRAME_MS;
    if (*acc_ms < 1000) // less than 1s passed
    {
        return 0;
    }
    else
    {
        *acc_ms -= 1000; // -1s from time_left
    }

    if (stats->time_left > 0)
    {
        --stats->time_left; // display 1s less
    }
    return stats->time_left <= 0; // return 1 when time_left reaches 0
}

int timer(int *acc_ms, int period_ms)
{
    *acc_ms += FRAME_MS;     // add frame time
    if (*acc_ms < period_ms) // period not reached yet
    {
        return 0;
    }

    else
    {
        *acc_ms -= period_ms; // period went by
        return 1;
    }
}

void safe_timer(GameStats *stats)
{
    if (stats->safe_time > 0) // if safe time is ON
    {
        stats->safe_time -= FRAME_MS; // decrease it by frame time
        if (stats->safe_time < 0)
            stats->safe_time = 0;
    }
}

void timers_init(Timers *timers)
{
    // set up base timers
    timers->acc_ms = 0;
    timers->star_ms = 0;
    timers->hunter_ms = 0;
    timers->flip_ms = 0;
    timers->blink_ms = 0;
    timers->wind_ms = 0;
    timers->fog_ms = 0;
    for (int i = 0; i < MAX_OF_HUNTERS; ++i)
    {
        timers->pause_ms[i] = rand() % PAUSE_MS; // randomize pause_ms for each hunter
    }
}

// ---------------- STATS --------------------

void stats_init(GameStats *stats)
{
    // set up base stats
    stats->level = 1;
    stats->stars_collected = 0;
    stats->stars_needed = 3;
    stats->time_left = 90;
    stats->lives = 10;
    stats->speed = 1;
    stats->stars_used = 0;
    stats->hunters_used = 0;
    stats->safe_time = 0;
    stats->albatros_active = 0;
    stats->albatros_used = 0;
    stats->num_of_stars = 3;
    stats->hunter_types[0] = 0;
    stats->hunter_types[1] = 1;
    stats->hunter_types[2] = 2;
    stats->min_speed = 1;
    stats->max_speed = 5;
    stats->hunter_bounces = 3;
    stats->hunter_speed = 2;
    stats->time_limit = 90;
    stats->star_spawn_ms = 3000;
    stats->hunter_spawn_ms = 6000;
    stats->damage = 1;
    stats->protection_time = 2000;
    stats->score = 0;
    stats->star_scoring_weight = 1;
    stats->PLAY_COLS = 80;
    stats->PLAY_ROWS = 20;
    stats->seed = time(NULL);
}

void draw_game_stats_hud(WINDOW *game_stats_hud, GameStats *stats, Wind *wind)
{
    werase(game_stats_hud);
    box(game_stats_hud, 0, 0);
    mvwprintw(game_stats_hud, 1, 3, "Player: %s | LVL: %d | Stars: %d/%d | Time: %ds | Life: %d | Speed: %d", stats->name, stats->level, stats->stars_collected, stats->stars_needed, stats->time_left, stats->lives, stats->speed);
    mvwprintw(game_stats_hud, 2, 3, "[Q]=QUIT [O]=-SPEED [P]=+SPEED [I]=ALBATROS  WIND: %c", wind->direction);
    wnoutrefresh(game_stats_hud);
}

// ---------------- SWALLOW --------------------

void swallow_init(Swallow *s, GameStats *stats)
{
    s->x = (stats->PLAY_COLS - 2 * BORDER - SWALLOW_W) / 2 + BORDER; // display swallow in the middle of the playfield
    s->y = (stats->PLAY_ROWS - 2 * BORDER - SWALLOW_H) / 2 + BORDER;
    s->dx = 0;                  // dx = -1 LEFT, dx = 1 RIGHT
    s->dy = 0;                  // dy = -1 UP, dy = 1 DOWN
    s->swallow_shape[0] = '\\'; // set up base shape for swallow
    s->swallow_shape[1] = '^';
    s->swallow_shape[2] = '/';
    s->swallow_shape_flip[0] = '/'; // set up base shape for swallow wings flip
    s->swallow_shape_flip[1] = '^';
    s->swallow_shape_flip[2] = '\\';
}

void draw_swallow(WINDOW *game_window, Swallow *s, int *flip_ms)
{
    // current position of swallow (integer)
    int posX = (int)s->x;
    int posY = (int)s->y;

    static int flip = 0;
    if (timer(flip_ms, FLIP_MS)) // flip wings per flip_ms
    {
        flip++;
    }

    if (flip % 2 == 0)
    {

        wattron(game_window, COLOR_PAIR(SWALLOW_COLOR));
        mvwaddnstr(game_window, posY, posX, s->swallow_shape, SWALLOW_W);
        wattroff(game_window, COLOR_PAIR(SWALLOW_COLOR));
    }
    else
    {
        wattron(game_window, COLOR_PAIR(SWALLOW_COLOR));
        mvwaddnstr(game_window, posY, posX, s->swallow_shape_flip, SWALLOW_W);
        wattroff(game_window, COLOR_PAIR(SWALLOW_COLOR));
    }

    wnoutrefresh(game_window); // wait with refreshing to doupdate
}

void swallow_direction(Swallow *s, int cmd)
{
    switch (cmd) // change diredtion based on command
    {
    case UP:
        s->dx = 0;
        s->dy = -1;
        break;
    case DOWN:
        s->dx = 0;
        s->dy = 1;
        break;
    case LEFT:
        s->dx = -1;
        s->dy = 0;
        break;
    case RIGHT:
        s->dx = 1;
        s->dy = 0;
        break;
    default:
        break;
    }
}

void move_swallow(Swallow *s, GameStats *st, Wind *w, Fog *f)
{
    if (st->albatros_active && st->albatros_used) // cant move while in taxi albatros
    {
        return;
    }

    float spd = st->speed + w->bonus; // speed affected by wind

    if (s->dx == 0 && s->dy == 0) // if no direction
    {
        s->dx = 0;
        s->dy = -1; // MUST move UP
    }

    int left_bound = BORDER + f->left;
    int right_bound = (st->PLAY_COLS - BORDER - SWALLOW_W) - f->right;

    float at_x_bound = (s->x <= left_bound) || (s->x >= right_bound);                    // touching horizontal border
    float at_y_bound = (s->y <= BORDER) || (s->y >= st->PLAY_ROWS - BORDER - SWALLOW_H); // touching vertical border

    if (at_x_bound)
    {
        if (s->x <= left_bound)
        {
            s->x = left_bound;
            s->dx = 1;           // change the direction to RIGHT
            s->x += s->dx * spd; // bounce to the opposite direction
        }
        else if (s->x >= right_bound)
        {
            s->x = right_bound;
            s->dx = -1;          // change the direction to LEFT
            s->x += s->dx * spd; // bounce to the opposite direction
        }
    }
    else
    {
        float newX = s->x + s->dx * spd;
        if (newX <= left_bound) // preventing next step to diseapear into border
        {
            s->x = left_bound;
            s->dx = 1; // change the direction to RIGHT
        }
        else if (newX >= right_bound)
        {
            s->x = right_bound;
            s->dx = -1; // change the direction to LEFT
        }
        else
        {
            s->x = newX;
        }
    }
    // BOUND Y
    if (at_y_bound)
    {
        if (s->y <= BORDER)
        {
            s->y = BORDER;
            s->dy = 1;           // change the direction to DOWN
            s->y += s->dy * spd; // bounce to the opposite direction
        }
        else if (s->y >= st->PLAY_ROWS - BORDER - SWALLOW_H)
        {
            s->y = st->PLAY_ROWS - BORDER - SWALLOW_H;
            s->dy = -1;          // change the direction to UP
            s->y += s->dy * spd; // bounce to the opposite direction
        }
    }
    else
    {
        float newY = s->y + s->dy * spd;
        if (newY <= BORDER)
        {
            s->y = BORDER;
            s->dy = 1; // change the direction to DOWN
        }
        else if (newY >= st->PLAY_ROWS - BORDER - SWALLOW_H)
        {
            s->y = st->PLAY_ROWS - BORDER - SWALLOW_H;
            s->dy = -1; // change the direction to UP
        }
        else
        {
            s->y = newY;
        }
    }
}

// ---------------- STARS --------------------

void star_init(Star *star, GameStats *stats)
{
    star->symbol = '*';                                          // ascii representation of stars
    star->x = BORDER + rand() % (stats->PLAY_COLS - 2 * BORDER); // randomize the spawn position of stars
    star->y = (float)BORDER;
    star->speed = (STAR_MIN_SPEED + rand() % STAR_MAX_SPEED) * 0.25; // randomize the speed of a star
}

void stars_update(Star stars[], Swallow *s, GameStats *stats)
{
    for (int i = 0; i < stats->stars_used; ++i)
    {
        stars[i].y += stars[i].speed; // movement of a star
        int posY = (int)stars[i].y;
        int posX = stars[i].x;

        // checking if stars fell to the bottom
        if (posY >= stats->PLAY_ROWS - BORDER)
        {
            stars[i].y = BORDER;
            stars[i].x = BORDER + rand() % (stats->PLAY_COLS - 2 * BORDER);     // randomize the spawn position of stars
            stars[i].speed = (STAR_MIN_SPEED + rand() % STAR_MAX_SPEED) * 0.25; // randomize the speed of a star
        }

        // checking if swallow touched the star
        if (posY == (int)s->y && posX >= (int)s->x && posX <= (int)s->x + SWALLOW_W - 1)
        {
            stats->stars_collected++;
            stars[i].y = BORDER;
            stars[i].x = BORDER + rand() % (stats->PLAY_COLS - 2 * BORDER);     // randomize the spawn position of stars
            stars[i].speed = (STAR_MIN_SPEED + rand() % STAR_MAX_SPEED) * 0.25; // randomize the speed of a star
            continue;
        }
    }
}

void draw_stars(WINDOW *game_window, Star stars[], GameStats *stats, int *blink_ms)
{

    static int blink = 0;
    if (timer(blink_ms, BLINK_MS)) // star blink per blink_ms
    {
        blink++;
    }

    if (blink % 2 == 0) // enable or disable color
    {
        wattron(game_window, COLOR_PAIR(STAR_COLOR));
    }
    else
    {
        wattroff(game_window, COLOR_PAIR(STAR_COLOR));
    }

    for (int i = 0; i < stats->stars_used; ++i)
    {
        int posX = stars[i].x;
        int posY = (int)stars[i].y;

        mvwaddch(game_window, posY, posX, stars[i].symbol);
    }

    wattroff(game_window, COLOR_PAIR(STAR_COLOR));

    wnoutrefresh(game_window); // wait with refreshing to doupdate
}

void stars_spawn(Star stars[], GameStats *stats, int *star_ms)
{
    if (timer(star_ms, stats->star_spawn_ms) && stats->stars_used < stats->num_of_stars) // if star_spawn_ms passed and there are available stars
    {
        star_init(&stars[stats->stars_used], stats); // spawn star
        stats->stars_used++;                         // increese number of stars spawned
    }
}

// ---------------- HUNTERS --------------------

void hunters_init(Hunter hs[], GameStats *stats)
{
    for (int i = 0; i < MAX_OF_HUNTERS; ++i)
    {
        hs[i].speed = (float)stats->hunter_speed;
        hs[i].vx = 0;
        hs[i].vy = 0;
        hs[i].bounces = stats->hunter_bounces;
        hs[i].type = stats->hunter_types[rand() % 3]; // randomize hunter's type from 3 available from config file
        hs[i].pause = 0;

        if (hs[i].type == 0) // type=0 1x2
        {
            hs[i].width = 1;
            hs[i].height = 2;
        }
        else if (hs[i].type == 1) // type=1 2x1
        {
            hs[i].width = 2;
            hs[i].height = 1;
        }
        else if (hs[i].type == 2) // type=2 1x3
        {
            hs[i].width = 1;
            hs[i].height = 3;
        }
        else if (hs[i].type == 3) // type=3 3x1
        {
            hs[i].width = 3;
            hs[i].height = 1;
        }
        else if (hs[i].type == 4) // type=4 2x2
        {
            hs[i].width = 2;
            hs[i].height = 2;
        }

        hs[i].x = BORDER;
        hs[i].y = BORDER + (rand() % (stats->PLAY_ROWS - BORDER - hs[i].height)); // randomize the position Y of a hunter when spawned
    }
}

void draw_hunters(WINDOW *game_w, Hunter hs[], GameStats *stats)
{
    wattron(game_w, COLOR_PAIR(HUNTER_COLOR));
    for (int i = 0; i < stats->hunters_used; ++i)
    {
        int posX = (int)hs[i].x;
        int posY = (int)hs[i].y;

        switch (hs[i].type) // draw hunters ascii by type
        {
        case 0:
        {
            mvwprintw(game_w, posY - 1, posX, "%d", hs[i].bounces);
            mvwaddnstr(game_w, posY, posX, "^", hs[i].width);
            mvwaddnstr(game_w, posY + 1, posX, "#", hs[i].width);
            break;
        }
        case 1:
        {
            mvwprintw(game_w, posY - 1, posX, "%d", hs[i].bounces);
            mvwaddnstr(game_w, posY, posX, "<>", hs[i].width);
            break;
        }
        case 2:
        {
            mvwprintw(game_w, posY - 1, posX, "%d", hs[i].bounces);
            mvwaddnstr(game_w, posY, posX, "^", hs[i].width);
            mvwaddnstr(game_w, posY + 1, posX, "#", hs[i].width);
            mvwaddnstr(game_w, posY + 2, posX, "#", hs[i].width);
            break;
        }
        case 3:
        {
            mvwprintw(game_w, posY - 1, posX + 1, "%d", hs[i].bounces);
            mvwaddnstr(game_w, posY, posX, "<#>", hs[i].width);
            break;
        }
        case 4:
        {
            mvwprintw(game_w, posY - 1, posX, "%d", hs[i].bounces);
            mvwaddnstr(game_w, posY, posX, "^^", hs[i].width);
            mvwaddnstr(game_w, posY + 1, posX, "##", hs[i].width);
            break;
        }
        }
    }
    wattroff(game_w, COLOR_PAIR(HUNTER_COLOR));
    wnoutrefresh(game_w); // wait with refreshing to doupdate
}

void hunter_direction(Hunter *hunter, Swallow *s)
{
    float dx = s->x - hunter->x;            // distance x from hunter to swallow
    float dy = s->y - hunter->y;            // distance y from hunter to swallow
    float route = sqrtf(dx * dx + dy * dy); // distance between hunter and swallow

    // setting up a direction without the length
    float vx = dx / route;
    float vy = dy / route;

    float step = hunter->speed * 0.25; // one step, *0.25 so it doesnt fly too fast

    // movement of hunter
    hunter->vx = vx * step;
    hunter->vy = vy * step;
}

void hunters_update(Hunter h[], Swallow *s, GameStats *c)
{
    for (int i = 0; i < c->hunters_used; ++i)
    {
        if (h[i].pause == -HUNTER_PAUSE) // first frame of dash
        {
            hunter_direction(&h[i], s); // new direction (huntr -> swallow)
        }

        if (h[i].pause < 0) // hunter is dashing
        {
            // speed * 2
            h[i].x += h[i].vx * 2;
            h[i].y += h[i].vy * 2;

            h[i].pause += FRAME_MS; // increase pause every frame
            if (h[i].pause >= 0)
            {
                h[i].pause = 0;
            }
        }

        else if (h[i].pause == 0) // back to normal (no pause, no dash)
        {
            // base speed
            h[i].x += h[i].vx;
            h[i].y += h[i].vy;
        }

        // horizontal border collision
        if (h[i].x <= (float)BORDER)
        {
            h[i].x = (float)BORDER;
            h[i].vx *= -1;  // change direction to opposite
            h[i].bounces--; // decrease number of bounces left
        }
        else if (h[i].x > (float)(c->PLAY_COLS - BORDER - h[i].width))
        {
            h[i].x = (float)(c->PLAY_COLS - BORDER - h[i].width);
            h[i].vx *= -1;  // change direction to opposite
            h[i].bounces--; // decrease number of bounces left
        }

        // vertical border collision
        if (h[i].y <= (float)BORDER)
        {
            h[i].y = (float)BORDER;
            h[i].vy *= -1;  // change direction to opposite
            h[i].bounces--; // decrease number of bounces left
        }
        else if (h[i].y > (float)(c->PLAY_ROWS - BORDER - h[i].height))
        {
            h[i].y = (float)(c->PLAY_ROWS - BORDER - h[i].height);
            h[i].vy *= -1;  // change direction to opposite
            h[i].bounces--; // decrease number of bounces left
        }

        // swallow - hunter collision
        int hx = (int)h[i].x;
        int hy = (int)h[i].y;
        if ((s->x <= hx + h[i].width - 1) &&  // left side of swallow <= right side of hunter
            (hx <= s->x + SWALLOW_W - 1) &&   // left side of hunter <= right side of swallow (w polaczeniu pozycje x nakladaja sie)
            (s->y <= hy + h[i].height - 1) && // upper side of swallow is above down side of hunter
            (hy <= s->y + SWALLOW_H - 1))     // upper side of hunter is above down side of swallow (w polaczeniu pozycje y nakladaja sie)
        {
            if (c->safe_time == 0 && c->albatros_used == 0) // protection off, swallow not in taxi
            {
                c->lives -= c->damage;             // lives - dmg
                c->safe_time = c->protection_time; // add protection time
            }
        }

        if (h[i].bounces <= 0) // despawn hunter if bounces are equal to 0
        {
            h[i] = h[c->hunters_used - 1]; // set current hunter to the last from the array
            c->hunters_used--;             // remove the last one from array
            i--;
            continue;
        }
    }
}

void hunters_spawn(Hunter hunters[], GameStats *stats, Swallow *s, int *hunter_ms)
{
    if (timer(hunter_ms, stats->hunter_spawn_ms) && stats->hunters_used < MAX_OF_HUNTERS) // hunter spawn ms went by, hunters on playfield < max num of hunters
    {
        int i = stats->hunters_used; // setting up parameters for new hunter with index i

        hunters[i].x = (float)BORDER;
        hunters[i].y = (float)(BORDER + rand() % (stats->PLAY_ROWS - BORDER - hunters[i].height)); // randomize the position Y of a hunter when spawned

        int level_time = stats->time_limit - (10 * stats->level);                                          // decrease time limit in each level
        hunters[i].bounces = stats->hunter_bounces + stats->level + ((level_time - stats->time_left) / 4); // increase hunter bounces with time during the level
        hunters[i].pause = 0;

        hunter_direction(&hunters[i], s); // set hunters direction to swallow
        stats->hunters_used++;            // increase the number of hunters used
    }
}

void hunter_heading_to_swallow(Hunter hunters[], Swallow *s, GameStats *stats)
{
    for (int i = 0; i < stats->hunters_used; ++i)
    {
        // center of the hunter
        float hunter_x = (float)hunters[i].x + (hunters[i].width * 0.5);
        float hunter_y = (float)hunters[i].y + (hunters[i].height * 0.5);

        // center of the swallow
        float swallow_x = (float)s->x + (SWALLOW_W * 0.5);
        float swallow_y = (float)s->y + (SWALLOW_H * 0.5);

        float dx = swallow_x - hunter_x; // distance x from hunter to swallow
        float dy = swallow_y - hunter_y; // distance y from hunter to swallow

        // checking if the direction of hunter is correct
        float if_heading = (hunters[i].vx * dx) + (hunters[i].vy * dy);

        // > 0 equals to hunter is getting closer to swallow
        if (if_heading > 0)
        {
            hunters[i].heading = 1; // on the path
        }
        else
        {
            hunters[i].heading = 0; // wrong way
        }
    }
}

void hunters_pause(Hunter hunters[], GameStats *stats, int pause_ms[])
{

    for (int i = 0; i < stats->hunters_used; ++i)
    {
        if (hunters[i].pause > 0) // hunter in pause, waiting to dash
        {
            hunters[i].pause -= FRAME_MS; // decreasing time frame
            if (hunters[i].pause <= 0)
                hunters[i].pause = -HUNTER_PAUSE; // start of dashing (2s)
            continue;
        }
        if (hunters[i].pause < 0) // hunter is dashing, hunters_update is updating
        {
            continue;
        }

        if (timer(&pause_ms[i], PAUSE_MS) && hunters[i].heading == 0) // if hunter is not heading to swallow, set up a pause timer for hunter
        {
            hunters[i].pause = HUNTER_PAUSE; // start pause (before dash)
        }
    }
}

// ---------------- ALBATROS TAXI --------------------

void albatros_init(Albatros *albatros, GameStats *stats)
{
    albatros->speed = 1;
    albatros->height = 2;
    albatros->width = 3;
    albatros->dx = 1; // always goes right
    albatros->dy = 0;
    albatros->x = BORDER;
    albatros->y = BORDER + (rand() % (stats->PLAY_ROWS - BORDER - albatros->height)); // randomize taxi's y position
}

void draw_albatros(WINDOW *game_window, Albatros *albatros, GameStats *stats)
{
    int posX = albatros->x;
    int posY = albatros->y;

    if (stats->albatros_used == 1) // draw albatros with color 2 if occupied by swallow
    {
        wattron(game_window, COLOR_PAIR(ALBATROS_COLOR2));
        mvwaddnstr(game_window, posY, posX, "/^>", albatros->width);
        mvwaddnstr(game_window, posY + 1, posX, "\\_>", albatros->width);
        wattroff(game_window, COLOR_PAIR(ALBATROS_COLOR2));
    }
    else // draw with base color
    {
        wattron(game_window, COLOR_PAIR(ALBATROS_COLOR));
        mvwaddnstr(game_window, posY, posX, "/^>", albatros->width);
        mvwaddnstr(game_window, posY + 1, posX, "\\_>", albatros->width);
        wattroff(game_window, COLOR_PAIR(ALBATROS_COLOR));
    }

    wnoutrefresh(game_window); // wait with refreshing to doupdate
}

void albatros_update(Albatros *albatros, Swallow *s, GameStats *stats)
{
    albatros->x += albatros->dx * albatros->speed; // movement of albatros taxi

    if (!stats->albatros_used) // collision taxi and swallow
    {
        if ((s->x <= albatros->x + albatros->width - 1) &&  // left side of swallow <= right side of albatros
            (albatros->x <= s->x + SWALLOW_W - 1) &&        // left side of albatros <= right side of swallow (pozycje x nakladaja sie)
            (s->y <= albatros->y + albatros->height - 1) && // upper side of swallow <= bottom side of albatros
            (albatros->y <= s->y + SWALLOW_H - 1))          // upper side of albatros <= bottom side of swallow (pozycje y nakladają sie)
        {
            stats->albatros_used = 1; // albatros is in use (swallow inside)
        }
    }

    if (albatros->x >= stats->PLAY_COLS - BORDER - albatros->width) // if albatros drives out the playfield
    {
        if (stats->albatros_used) // if swallow was inside of the taxi
        {
            // reset map, provide safe zone
            stats->hunters_used = 0;
            stats->stars_used = 0;
            stats->albatros_active = 0;
            stats->albatros_used = 0;
            swallow_init(s, stats);
        }
        else // if swallow was not inside, taxi disapears
        {
            stats->albatros_active = 0;
            stats->albatros_used = 0;
        }
    }
}

void draw_swallow_albatros(WINDOW *game_window, Swallow *s, Albatros *albatros, GameStats *stats, int *flip_ms)
{
    werase(game_window);
    box(game_window, 0, 0);

    if (!(stats->albatros_active && stats->albatros_used)) // will not execute only if taxi is active and in use
    {
        draw_swallow(game_window, s, flip_ms); // draw only swallow
    }
    if (stats->albatros_active) // check if albatros taxi is active
    {
        draw_albatros(game_window, albatros, stats); // draw albatros taxi
    }
}

// ---------------- WIND --------------------

void wind_init(Wind *wind)
{
    // base stats for wind
    wind->dx = 0;
    wind->dy = 0;
    wind->bonus = 0;
    wind->direction = ' ';
}

void wind_dir(Wind *wind)
{
    int wind_dir = rand() % 4; // randomize the wind direction
    switch (wind_dir)
    {
    case 0:
        wind->dx = 1;
        wind->dy = 0;
        wind->direction = '>';
        break;
    case 1:
        wind->dx = -1;
        wind->dy = 0;
        wind->direction = '<';
        break;
    case 2:
        wind->dx = 0;
        wind->dy = 1;
        wind->direction = 'v';
        break;
    case 3:
        wind->dx = 0;
        wind->dy = -1;
        wind->direction = '^';
        break;
    }
}

void wind_bonus(Wind *wind, Swallow *s)
{
    if (s->dx == wind->dx && s->dy == wind->dy) // swallow direction is equal to wind direction
    {
        wind->bonus = 0.25; // boost by 25%
    }
    else if (s->dx == (wind->dx * -1) && s->dy == (wind->dy * -1)) // swallow direction is opposite to wind direction
    {
        wind->bonus = -0.25; // slow by 25%
    }
    else
    {
        wind->bonus = 0; // otherwise do nothing
    }
}

void wind_update(Wind *wind, int *wind_ms)
{
    if (timer(wind_ms, WIND_CHANGE_MS)) // change direction of wind every wind_change_ms
    {
        wind_dir(wind);
    }
}

// ---------------- FOG --------------------

void fog_init(Fog *fog)
{
    // base stats for fog
    fog->left = 0;
    fog->right = 0;
    fog->width = FOG_WIDTH;
}

void fog_update(Fog *fog, int *fog_ms, GameStats *stats)
{
    if (timer(fog_ms, FOG_PERIOD_MS)) // shrink fog every fog_period_ms
    {
        int avail_space = stats->PLAY_COLS - (fog->left + fog->right); // available space left for swallow movement

        if (avail_space <= FOG_MIN_SPACE) // if available space is lower than min. space left by fog
        {
            return; // dont expand fog anymore
        }

        // expand fog at left and right border
        fog->left += fog->width;
        fog->right += fog->width;
    }
}

void draw_fog(WINDOW *game_window, Fog *fog, GameStats *stats)
{

    if (fog->left == 0 && fog->right == 0) // dont draw if there is no fog
    {
        return;
    }

    wattron(game_window, COLOR_PAIR(FOG_COLOR));

    // loop for left column of fog
    for (int x = BORDER; x < BORDER + fog->left; ++x)
    {
        for (int y = BORDER; y < stats->PLAY_ROWS - BORDER; ++y)
        {
            mvwaddch(game_window, y, x, ' ');
        }
    }

    // loop for right column of fog
    for (int x = stats->PLAY_COLS - BORDER - fog->right; x <= stats->PLAY_COLS - BORDER - 1; ++x)
    {
        for (int y = BORDER; y < stats->PLAY_ROWS - BORDER; ++y)
        {
            mvwaddch(game_window, y, x, ' ');
        }
    }

    wattroff(game_window, COLOR_PAIR(FOG_COLOR));
    wnoutrefresh(game_window); // wait for doupdate
}

// ---------------- FUNCTIONALS & GAME LOOP --------------------

void change_speed(GameStats *stats, int ch)
{
    // if key pressed ('p' or 'o') increase/decrease speed of swallow including min and max
    if (ch == INCREASE_SPEED && stats->speed < stats->max_speed)
    {
        stats->speed++;
    }
    else if (ch == DECREASE_SPEED && stats->speed > stats->min_speed)
    {
        stats->speed--;
    }
}

void new_level(GameStats *stats)
{
    stats->level++; // increase level number
    stats->stars_collected = 0;
    stats->stars_needed += 3;                                   // add 3 stars to finish the level
    stats->time_left = stats->time_limit - (10 * stats->level); // decrease time limit
    // deactivate everything else that might be on screen except swallow
    stats->hunters_used = 0;
    stats->stars_used = 0;
    stats->albatros_active = 0;
    stats->albatros_used = 0;
}

void add_score(GameStats *stats)
{
    // compute score from time used, stars collected, life remaining, and difficulty
    stats->score += stats->time_left * (stats->stars_collected * stats->star_scoring_weight) * (stats->lives + 1) * stats->level;
}

void actors_loop(Swallow *swallow, GameStats *stats, Wind *wind, Fog *fog, Star stars[], Hunter hunters[], Albatros *albatros, Timers *timers)
{
    // actors functions
    move_swallow(swallow, stats, wind, fog);
    stars_update(stars, swallow, stats);
    hunter_heading_to_swallow(hunters, swallow, stats);
    hunters_pause(hunters, stats, timers->pause_ms);
    hunters_update(hunters, swallow, stats);

    if (stats->albatros_active)
    {
        albatros_update(albatros, swallow, stats);
    }
    // never display negative lives
    if (stats->lives < 0)
    {
        stats->lives = 0;
    }
}

void draw_loop(WINDOW *game_window, WINDOW *game_stats_hud, Swallow *swallow, Albatros *albatros, GameStats *stats, Wind *wind, Fog *fog, Star stars[], Hunter hunters[], Timers *timers)
{
    // drawing functions
    draw_swallow_albatros(game_window, swallow, albatros, stats, &timers->flip_ms);
    draw_stars(game_window, stars, stats, &timers->blink_ms);
    draw_hunters(game_window, hunters, stats);
    draw_fog(game_window, fog, stats);
    draw_game_stats_hud(game_stats_hud, stats, wind);

    doupdate();
}

void mainLoop(WINDOW *game_window, WINDOW *game_stats_hud, GameStats *stats, Timers *t, Swallow *s, Star stars[], Hunter hs[], Albatros *albatros, Wind *wind, Fog *fog)
{
    timeout(FRAME_MS);

    // INPUT
    int ch;
    while (1)
    {
        ch = getch();

        // quit game
        if (ch == QUIT)
        {
            break;
        }
        if (ch != ERR)
        {
            // change speed
            if (ch == INCREASE_SPEED || ch == DECREASE_SPEED)
            {
                change_speed(stats, ch);
            }
            // spawn albatros taxi
            else if (ch == SPAWN_ALBATROS && stats->albatros_active == 0)
            {
                albatros_init(albatros, stats);
                stats->albatros_active = 1;
                stats->albatros_used = 0;
            }
            // swallow movement
            else
            {
                swallow_direction(s, ch);
            }
        }

        // TIMERS
        safe_timer(stats);
        if (countdown(stats, &t->acc_ms))
        {
            break;
        }

        // SPAWNS
        stars_spawn(stars, stats, &t->star_ms);
        hunters_spawn(hs, stats, s, &t->hunter_ms);

        // PHYSICS UPDATES
        wind_update(wind, &t->wind_ms);
        fog_update(fog, &t->fog_ms, stats);
        wind_bonus(wind, s);

        // ACTORS
        actors_loop(s, stats, wind, fog, stars, hs, albatros, t);

        // NEW LEVEL & END RULES
        if (stats->stars_collected == stats->stars_needed)
        {
            add_score(stats);
            new_level(stats);
            hunters_init(hs, stats);
        }

        // end if lives = 0 or level 3 completed
        if (stats->level > 3 || stats->lives <= 0)
        {
            break;
        }

        // DRAWING
        draw_loop(game_window, game_stats_hud, s, albatros, stats, wind, fog, stars, hs, t);
    }
    add_score(stats);                   // add score from the last level
    save_ranking(stats, "ranking.txt"); // save ranking
    end_screen(game_window, stats);     // display end screen
}

// ---------------- MAIN --------------------

int main()
{
    // INITIALIZATION OF NCURSES
    Start();

    // GAME STRUCTURES
    GameStats stats;
    Timers timers;
    Swallow swallow;
    Star stars[MAX_STARS];
    Hunter hunters[MAX_OF_HUNTERS];
    Albatros albatros;
    Wind wind;
    Fog fog;

    // INITIALIZATION OF STATS & CONFIG
    stats_init(&stats);
    loadConfig(&stats, "config.txt");
    srand(stats.seed);

    // WINDOWS GAME & HUD
    WINDOW *start_window = create_window(stats.PLAY_ROWS, stats.PLAY_COLS, OFFY, OFFX);
    WINDOW *game_window = create_window(stats.PLAY_ROWS, stats.PLAY_COLS, OFFY, OFFX);
    WINDOW *game_stats_hud = create_window(STATS_ROWS, stats.PLAY_COLS, OFFY + stats.PLAY_ROWS, OFFX);

    // START SCREEN
    start_screen(start_window, &stats);
    delwin(start_window);

    // INITIALIZATION OF ACTORS AND PHYSICS
    timers_init(&timers);
    swallow_init(&swallow, &stats);
    hunters_init(hunters, &stats);
    wind_init(&wind);
    fog_init(&fog);

    // GAME LOOP
    mainLoop(game_window, game_stats_hud, &stats, &timers, &swallow, stars, hunters, &albatros, &wind, &fog);

    // CLOSING WINDOWS
    close_windows(game_stats_hud, game_window);

    return 0;
}
