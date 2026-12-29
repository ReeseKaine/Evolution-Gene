// Scene 0x13, the stage list (0x8218D000 setup, 0x8217A108 update, 0x8218CB50 draw): the column of the
// normal game's stages 0-30 (0 the classic 1978 stage) going up the screen, the genes the player has
// evolved hanging off it at their sides, the stage's records or the gene's text beside the cursor.
// The original's globals: 0x8256C808 the stages shown, +0x80C the genes, +0x810 the gene just evolved
// (-1 none), +0x814 the items, +0x818/+0x81C/+0x820/+0x824 up/down/right/left, 0x82544590 the cursor,
// 0x8256F5C0 the items shown, 0x8256F5BC the scroll's kind, 0x82569DD8/DDC the scroll's goal, the
// list widget 0x8256F61C. The genes' table is in the game object (+0x1B38 on, +0x1B75 the parent item,
// +0x1BB2 the side, +0x1BEF the set, +0x1C2C the item); genes 0-11 are the ships.
#pragma once
#include "game/draw.h"
#include "game/game_obj.h"
#include "game/menu_widget.h"
#include "game/help_line.h"
#include "game/text.h"
#include <cstdint>
#include <vector>

namespace game {

struct StageListHost {
    virtual ~StageListHost() = default;
    virtual void sound(int32_t id) = 0;                          // 0x82219718
    virtual const char* sys_text(const char* name) = 0;          // 0x8215D308 (text.bin)
    virtual void help_set(const char* text) = 0;                 // 0x8222D238(text, 0x27B, 0x280, 100, -4)
    virtual void help_text(const char* text) = 0;                // 0x821A7AE8 (the picture's text only)
    virtual void help_update() = 0;                              // 0x8222D2B0
    virtual void help_draw(DrawList& d) = 0;                     // 0x8222D300
    virtual bool help_on() = 0;                                  // 0x8256E15C
    virtual void new_game() = 0;                                 // 0x82185AA8 (the stage's score and shots cleared)
};

constexpr uint32_t kGeneOn = 0x1B38, kGeneParent = 0x1B75, kGeneSide = 0x1BB2, kGeneSet = 0x1BEF, kGeneItem = 0x1C2C;
constexpr int32_t kGenes = 0x3D;

// 0x8217C548: the genes on in set s
int32_t count_genes(const GameObj& g, int32_t s);
// 0x8217C4D0 (a ship: 0-11), 0x8217C4F0 (0x36-0x39)
inline bool gene_ship(int32_t i) { return i >= 0 && i <= 0xB; }
inline bool gene_3x(int32_t i) { return i == 0x36 || i == 0x37 || i == 0x38 || i == 0x39; }

class StageList : public MenuCalls {
public:
    StageList(GameObj& g, const TextSource& tx, StageListHost& host) : g_(g), tx_(tx), host_(host) {}

    // the callbacks' addresses (the normal list; the extra lists 0x8217F060..; the challenge 0x8217A428..)
    static constexpr uint32_t kSelect = 0x8218CD30, kConfirm = 0x82219B78, kDone = 0x8218CF00, kCancel = 0x8218CF90;
    static constexpr uint32_t kXSelect = 0x8217F060, kXDone = 0x8217F258, kXCancel = 0x8217F308;
    static constexpr uint32_t kCSelect = 0x8217A428, kCDone = 0x8217A5F8, kCCancel = 0x8217A680;

    // which list: -1 the normal (scene 0x13), 0-4 the extra levels' (0x15: 0x8256E144 = +0x96C; globals
    // 0x82569C04.., items 0x82569C14, cursor 0x82543730), 6 the challenge (0x16: globals 0x8256906C..,
    // items 0x82569078, cursor 0x82543714)
    int32_t kind = -1;
    int32_t count() const;                // its stages: 0x1F, 9 (0x82023EF4), 99
    int32_t first() const;                // the first's number: 0, 0x82023F08[kind], 0x4C
    int32_t gene_set() const;             // its genes' set: 0, 0x82023EE0[kind] (kind + 1), 6

    MenuWidget w;                         // 0x8256F61C
    std::vector<MenuItem> items;          // 0x8256C814
    std::vector<int32_t> nav[4];          // up, down, right, left
    int32_t shown = 0, genes = 0, mark = -1, cursor = 0;
    // the items shown (0x8256F5C0) and the scroll's kind (0x8256F5BC) are the game object's +0x1DE8, +0x1DE4
    int32_t total() const { return g_.i32(0x1DE8); }
    int32_t scroll() const { return g_.i32(0x1DE4); }
    float goal_x = 0.0f, goal_y = 0.0f;
    // what the done / cancel callbacks asked for: 2 a stage (stage), 0x17 the arms select, 0x2C back
    int32_t next = -1, stage = 0;

    void alloc(int32_t n);                                       // 0x8218C948 / 0x8217EC18 (n items)
    void free();                                                 // 0x8218CA88
    void setup(int32_t mark_gene);                               // 0x8218D000 (the prompt bar: the app's)
    void setup_extra(int32_t mark_gene, int32_t list);           // 0x8217F380 (list -1: +0x96C)
    void setup_challenge(int32_t mark_gene);                     // 0x8217A6F0
    void update(const MenuPad& pad);                             // 0x8217A108
    void draw(DrawList& d, int32_t mode, int32_t frames);        // 0x8218CB50, 0x8217EDF8, 0x8217A270

    // the parts, as the original's functions
    void gene_items(int32_t start, int32_t set, int32_t mark_gene, uint32_t select);   // 0x8217C900
    void nav_column(int32_t n, int32_t limit, int32_t last);    // 0x821852D0 (the full game's)
    void nav_genes(int32_t base, int32_t n);                     // 0x821853E0
    void draw_column(DrawList& d, int32_t x, int32_t y, int32_t n, int32_t set, int32_t base, int32_t mark_gene);   // 0x82184BA8
    void gene_lines(DrawList& d, int32_t set, int32_t mark_gene);                       // 0x8217CE30
    void level_borders(DrawList& d, int32_t x, int32_t y);                             // 0x82185218
    void stage_info(DrawList& d, int32_t idx, int32_t kind, int32_t x, int32_t y);     // 0x8217D2E0
    void gene_info(DrawList& d, int32_t gene, int32_t x, int32_t y, int32_t dir);      // 0x8217D160
    void gene_panel(DrawList& d);                                                       // 0x8217D088
    void gene_focus(DrawList& d, int32_t x, int32_t y, int32_t c);                     // 0x82184D68
    void gene_text(int32_t gene);                                                       // 0x8217D010

    int32_t call(uint32_t fn, uint32_t a, int32_t b) override;

private:
    GameObj& g_;
    const TextSource& tx_;
    StageListHost& host_;
    int32_t select(int32_t idx);         // 0x8218CD30 / 0x8217F060 / 0x8217A428
    void finish_setup(int32_t cur, uint32_t done, uint32_t cancel, uint32_t sel);
    void stage_help(int32_t idx);
};

}  // namespace game
