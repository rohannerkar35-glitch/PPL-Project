/*
 * ================================================================
 *   DUNGEON OF THE FORGOTTEN KING — A Text Adventure RPG in C
 * ================================================================
 *
 *  STORY:
 *    You are a wandering adventurer who stumbled into the cursed
 *    dungeon of the Forgotten King. The exit is sealed until you
 *    find the three Crystal Shards scattered across 9 dark rooms.
 *    Monsters lurk. Potions hide. Traps wait. Escape... or die.
 *
 *  GROUP OF 3 — ROLE SPLIT:
 *    Member 1 → World & Player Setup   (structs, init, display)
 *    Member 2 → Combat System          (fight, damage, death)
 *    Member 3 → Exploration & Inventory (rooms, items, win/lose)
 *
 * ================================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ================================================================
 *  CONSTANTS
 * ================================================================ */
#define TOTAL_ROOMS     9
#define SHARDS_NEEDED   3
#define MAX_ITEMS       5
#define PLAYER_MAX_HP   100

/* Item types */
#define ITEM_NONE       0
#define ITEM_POTION     1
#define ITEM_SHARD      2
#define ITEM_SWORD      3
#define ITEM_SHIELD     4
#define ITEM_TRAP       5

/* Room event types */
#define EVENT_EMPTY     0
#define EVENT_MONSTER   1
#define EVENT_ITEM      2
#define EVENT_TRAP      3
#define EVENT_BOSS      4

/* ================================================================
 *  STRUCTS — Member 1 owns these definitions
 * ================================================================ */

typedef struct {
    char name[30];
    int  hp;
    int  maxHp;
    int  attack;
    int  defense;
    int  shards;
    int  inventory[MAX_ITEMS];   /* stores ITEM_* constants */
    int  itemCount;
    int  hasSword;               /* bonus attack if sword found */
    int  hasShield;              /* bonus defense if shield found */
} Player;

typedef struct {
    char name[30];
    int  hp;
    int  attack;
    char deathMsg[60];
} Monster;

typedef struct {
    char description[120];
    int  eventType;       /* EVENT_* constant */
    int  itemInRoom;      /* ITEM_* constant  */
    int  visited;         /* 0 = unvisited    */
    int  cleared;         /* 0 = danger still present */
} Room;

/* ================================================================
 *  MEMBER 1: World & Player Setup
 *  Functions: initPlayer, initRooms, displayStatus, displayMap
 * ================================================================ */

void initPlayer(Player *p) {
    printf("\n  Enter your hero's name: ");
    fgets(p->name, 30, stdin);
    p->name[strcspn(p->name, "\n")] = '\0';  /* strip newline */

    p->hp        = PLAYER_MAX_HP;
    p->maxHp     = PLAYER_MAX_HP;
    p->attack    = 15;
    p->defense   = 5;
    p->shards    = 0;
    p->itemCount = 0;
    p->hasSword  = 0;
    p->hasShield = 0;
    memset(p->inventory, ITEM_NONE, sizeof(p->inventory));
}

void initRooms(Room rooms[]) {
    /* Fixed layout — each room has a story description + event */
    struct { char desc[120]; int event; int item; } layout[TOTAL_ROOMS] = {
        { "The Entrance Hall. Dusty torches flicker. A rusted gate looms behind you.", EVENT_EMPTY,   ITEM_NONE   },
        { "The Armory. Broken weapons line the walls — but one sword still gleams.",   EVENT_ITEM,    ITEM_SWORD  },
        { "The Rat Warren. Squealing fills the dark. Something LARGE moves toward you.",EVENT_MONSTER, ITEM_NONE   },
        { "The Crypt. Rows of coffins. A faint glow pulses from one of them.",         EVENT_ITEM,    ITEM_SHARD  },
        { "The Throne Room. The Forgotten King's ghost ROARS to life!",                EVENT_BOSS,    ITEM_SHARD  },
        { "The Kitchen. Rotten food — but a healing potion sits on the shelf.",        EVENT_ITEM,    ITEM_POTION },
        { "The Library. Ancient tomes crumble. A pressure plate snaps underfoot!",     EVENT_TRAP,    ITEM_NONE   },
        { "The Guard Post. A skeleton warrior rattles to its feet.",                   EVENT_MONSTER, ITEM_NONE   },
        { "The Vault. The final shard rests here — guarded by a Stone Golem.",         EVENT_BOSS,    ITEM_SHARD  },
    };

    for (int i = 0; i < TOTAL_ROOMS; i++) {
        strcpy(rooms[i].description, layout[i].desc);
        rooms[i].eventType  = layout[i].event;
        rooms[i].itemInRoom = layout[i].item;
        rooms[i].visited    = 0;
        rooms[i].cleared    = 0;
    }
}

void displayStatus(Player *p) {
    int bars = (p->hp * 20) / p->maxHp;
    printf("\n  +-----------------------------------------+\n");
    printf("  | Hero: %-10s   HP: %3d/%-3d           |\n", p->name, p->hp, p->maxHp);
    printf("  | ATK: %2d  DEF: %2d   Shards: %d/%d          |\n",
           p->attack + (p->hasSword * 10),
           p->defense + (p->hasShield * 8),
           p->shards, SHARDS_NEEDED);
    printf("  | [");
    for (int i = 0; i < 20; i++) printf(i < bars ? "#" : "-");
    printf("] |\n");
    printf("  +-----------------------------------------+\n");
}

void displayMap(Room rooms[], int current) {
    /* 3x3 grid map */
    printf("\n  MAP (current = [*]):\n");
    printf("  +-------+-------+-------+\n");
    for (int row = 0; row < 3; row++) {
        printf("  |");
        for (int col = 0; col < 3; col++) {
            int idx = row * 3 + col;
            if (idx == current)        printf(" [*R%-2d] |", idx + 1);
            else if (!rooms[idx].visited) printf("  ????  |");
            else if (rooms[idx].cleared)  printf("  ok%-2d  |", idx + 1);
            else                          printf("  R%-2d!  |", idx + 1);
        }
        printf("\n  +-------+-------+-------+\n");
    }
    printf("  Rooms marked ! still have danger.\n\n");
}

/* ================================================================
 *  MEMBER 2: Combat System
 *  Functions: makeMonster, fight, usePotionInBattle
 * ================================================================ */

Monster makeMonster(int isBoss, int roomIndex) {
    Monster m;
    if (isBoss && roomIndex == 4) {
        strcpy(m.name, "Forgotten King");
        m.hp     = 80;
        m.attack = 22;
        strcpy(m.deathMsg, "The King wails and dissolves into shadow!");
    } else if (isBoss) {
        strcpy(m.name, "Stone Golem");
        m.hp     = 70;
        m.attack = 18;
        strcpy(m.deathMsg, "The Golem cracks apart, shards raining down!");
    } else if (roomIndex == 2) {
        strcpy(m.name, "Giant Rat");
        m.hp     = 30;
        m.attack = 10;
        strcpy(m.deathMsg, "The rat squeals and goes limp.");
    } else {
        strcpy(m.name, "Skeleton Warrior");
        m.hp     = 45;
        m.attack = 14;
        strcpy(m.deathMsg, "Bones clatter to the floor. Peace at last.");
    }
    return m;
}

int usePotionInBattle(Player *p) {
    /* Search inventory for a potion */
    for (int i = 0; i < p->itemCount; i++) {
        if (p->inventory[i] == ITEM_POTION) {
            int heal = 35;
            p->hp += heal;
            if (p->hp > p->maxHp) p->hp = p->maxHp;
            /* Remove potion from inventory */
            for (int j = i; j < p->itemCount - 1; j++)
                p->inventory[j] = p->inventory[j + 1];
            p->itemCount--;
            printf("  You gulp the potion! +%d HP restored.\n", heal);
            return 1;
        }
    }
    printf("  No potions left!\n");
    return 0;
}

/* Returns 1 if player wins, 0 if player dies */
int fight(Player *p, Monster *m) {
    printf("\n  *** COMBAT: %s vs %s ***\n", p->name, m->name);
    printf("  Enemy HP: %d  Attack: %d\n\n", m->hp, m->attack);

    int round = 1;
    while (m->hp > 0 && p->hp > 0) {
        printf("  -- Round %d --\n", round++);
        printf("  (1) Attack  (2) Use Potion  (3) Try to Flee\n");
        printf("  > ");

        int choice;
        scanf("%d", &choice);

        if (choice == 1) {
            int playerAtk = p->attack + (p->hasSword ? 10 : 0)
                            + (rand() % 6);          /* 0-5 random bonus */
            int dmgToMonster = playerAtk - (rand() % 4);
            if (dmgToMonster < 1) dmgToMonster = 1;
            m->hp -= dmgToMonster;
            printf("  You strike for %d damage! (Enemy HP: %d)\n",
                   dmgToMonster, m->hp > 0 ? m->hp : 0);

        } else if (choice == 2) {
            usePotionInBattle(p);

        } else if (choice == 3) {
            /* 40% chance to flee */
            if (rand() % 10 < 4) {
                printf("  You dash away into the corridor!\n");
                return -1;   /* fled — neither win nor lose */
            } else {
                printf("  Blocked! The enemy cuts off your escape!\n");
            }
        } else {
            printf("  Invalid choice — you hesitate!\n");
        }

        /* Monster attacks back if alive */
        if (m->hp > 0) {
            int def    = p->defense + (p->hasShield ? 8 : 0);
            int dmgToP = m->attack - def + (rand() % 6);
            if (dmgToP < 1) dmgToP = 1;
            p->hp -= dmgToP;
            printf("  %s hits you for %d damage! (Your HP: %d)\n\n",
                   m->name, dmgToP, p->hp > 0 ? p->hp : 0);
        }
    }

    if (p->hp <= 0) return 0;   /* player dead */

    printf("  %s\n", m->deathMsg);
    return 1;   /* player won */
}

/* ================================================================
 *  MEMBER 3: Exploration & Inventory
 *  Functions: collectItem, enterRoom, printInventory, checkWin
 * ================================================================ */

void printInventory(Player *p) {
    printf("\n  INVENTORY (%d/%d slots):\n", p->itemCount, MAX_ITEMS);
    if (p->itemCount == 0) {
        printf("  (empty)\n");
        return;
    }
    char *names[] = { "Nothing", "Healing Potion", "Crystal Shard",
                      "Iron Sword", "Wooden Shield", "Trap (danger!)" };
    for (int i = 0; i < p->itemCount; i++)
        printf("  [%d] %s\n", i + 1, names[p->inventory[i]]);
}

void collectItem(Player *p, int itemType) {
    switch (itemType) {
        case ITEM_SHARD:
            p->shards++;
            printf("  >> You found a CRYSTAL SHARD! (%d/%d)\n",
                   p->shards, SHARDS_NEEDED);
            break;
        case ITEM_POTION:
            if (p->itemCount < MAX_ITEMS) {
                p->inventory[p->itemCount++] = ITEM_POTION;
                printf("  >> You picked up a HEALING POTION.\n");
            } else {
                printf("  >> Inventory full! You leave the potion.\n");
            }
            break;
        case ITEM_SWORD:
            p->hasSword = 1;
            printf("  >> You grab the IRON SWORD! Attack +10.\n");
            break;
        case ITEM_SHIELD:
            p->hasShield = 1;
            printf("  >> You hoist the WOODEN SHIELD! Defense +8.\n");
            break;
        default:
            break;
    }
}

/* Returns 0 = continue, 1 = player died, 2 = player won */
int enterRoom(Player *p, Room rooms[], int idx) {
    Room *r = &rooms[idx];
    r->visited = 1;

    printf("\n  ================================================\n");
    printf("  ROOM %d: %s\n", idx + 1, r->description);
    printf("  ================================================\n");

    if (r->cleared) {
        printf("  (This room is already cleared. Nothing here.)\n");
        return 0;
    }

    /* Handle room event */
    if (r->eventType == EVENT_TRAP) {
        printf("\n  CLICK! A trap snaps! You take 20 damage!\n");
        p->hp -= 20;
        r->cleared = 1;
        if (p->hp <= 0) {
            printf("  The trap was fatal. You collapse...\n");
            return 1;
        }
    }

    if (r->eventType == EVENT_MONSTER || r->eventType == EVENT_BOSS) {
        Monster m = makeMonster(r->eventType == EVENT_BOSS, idx);
        int result = fight(p, &m);
        if (result == 0) return 1;        /* player died */
        if (result == -1) return 0;       /* fled — room NOT cleared */
        r->cleared = 1;
    } else {
        r->cleared = 1;
    }

    /* Collect item after clearing */
    if (r->itemInRoom != ITEM_NONE)
        collectItem(p, r->itemInRoom);

    if (p->hp <= 0) return 1;

    /* Check win condition */
    if (p->shards >= SHARDS_NEEDED) return 2;

    return 0;
}

int chooseRoom(Room rooms[], int current) {
    int row = current / 3, col = current % 3;
    int options[4], count = 0;

    /* Up / Down / Left / Right on the 3x3 grid */
    if (row > 0) options[count++] = current - 3;
    if (row < 2) options[count++] = current + 3;
    if (col > 0) options[count++] = current - 1;
    if (col < 2) options[count++] = current + 1;

    printf("\n  You are in Room %d. Type a room number to move there:\n", current + 1);
    for (int i = 0; i < count; i++) {
        int r = options[i];
        printf("    Room %d", r + 1);
        if (!rooms[r].visited) printf(" (unexplored)");
        else if (rooms[r].cleared) printf(" (cleared)");
        else printf(" (DANGER!)");
        printf("\n");
    }
    printf("    0  = check inventory\n");
    printf("  Enter room number: ");

    int c;
    scanf("%d", &c);

    if (c == 0) return -1;

    for (int i = 0; i < count; i++) {
        if (c == options[i] + 1)
            return options[i];
    }

    printf("  Cannot reach Room %d from here! Pick an adjacent room.\n", c);
    return current;
}

/* ================================================================
 *  MAIN — orchestrates all three members' work
 * ================================================================ */
int main() {
    srand((unsigned int)time(NULL));

    Player player;
    Room   rooms[TOTAL_ROOMS];

    /* ---- Title Screen ---- */
    printf("\n");
    printf("  ██████╗ ██╗   ██╗███╗   ██╗ ██████╗ ███████╗ ██████╗ ███╗  \n");
    printf("  ██╔══██╗██║   ██║████╗  ██║██╔════╝ ██╔════╝██╔═══██╗████╗ \n");
    printf("  ██║  ██║██║   ██║██╔██╗ ██║██║  ███╗█████╗  ██║   ██║██╔██╗\n");
    printf("  ██║  ██║██║   ██║██║╚██╗██║██║   ██║██╔══╝  ██║   ██║██║╚██╗\n");
    printf("  ██████╔╝╚██████╔╝██║ ╚████║╚██████╔╝███████╗╚██████╔╝██║ ╚██╗\n");
    printf("  ╚═════╝  ╚═════╝ ╚═╝  ╚═══╝ ╚═════╝ ╚══════╝ ╚═════╝ ╚═╝  ╚═╝\n");
    printf("         OF THE FORGOTTEN KING  —  A Dungeon Adventure\n\n");
    printf("  STORY: You are trapped. Three Crystal Shards seal your exit.\n");
    printf("         Nine rooms. Monsters. Traps. Treasures. Escape... or die.\n\n");

    /* Member 1: Setup */
    initPlayer(&player);
    initRooms(rooms);

    int currentRoom = 0;
    int status      = 0;
    char playAgain;

    do {
        currentRoom = 0;
        initRooms(rooms);
        player.hp      = player.maxHp;
        player.shards  = 0;
        player.itemCount = 0;
        player.hasSword  = 0;
        player.hasShield = 0;
        memset(player.inventory, ITEM_NONE, sizeof(player.inventory));
        status = 0;

        printf("\n  Your quest begins, %s. Find the 3 Crystal Shards!\n", player.name);

        while (status == 0) {
            displayStatus(&player);
            displayMap(rooms, currentRoom);

            /* Member 3: Enter the current room */
            status = enterRoom(&player, rooms, currentRoom);
            if (status != 0) break;

            /* Choose next room — loop until player actually moves */
            int next = currentRoom;
            while (next == currentRoom) {
                next = chooseRoom(rooms, currentRoom);
                if (next == -1) {
                    /* Inventory view — show it, then ask again */
                    printInventory(&player);
                    next = currentRoom;  /* keep looping */
                }
            }
            currentRoom = next;
        }

        /* ---- End Screen ---- */
        if (status == 1) {
            printf("\n  *** YOU HAVE FALLEN ***\n");
            printf("  The dungeon claims another soul. %s is forgotten.\n", player.name);
        } else if (status == 2) {
            printf("\n  *** YOU ESCAPED! ***\n");
            printf("  The three shards glow — the gate SHATTERS open!\n");
            printf("  %s strides into the sunlight, a legend born.\n", player.name);
            printf("  Remaining HP: %d / %d\n", player.hp, player.maxHp);
        }

        printf("\n  Play again? (y/n): ");
        scanf(" %c", &playAgain);

    } while (playAgain == 'y' || playAgain == 'Y');

    printf("\n  Thanks for playing! May your torches never go out.\n\n");
    return 0;
}