// —————— headers ————————————————————————— //
#include "lcd.h"
#include <inttypes.h>
// —————— headers ————————————————————————— //


// —————— global vars ————————————————————— //
struct SecretWord { char key[10]; };
U8G2_ST7920_128X64_1_SW_SPI screen(U8G2_R0, E_PIN, RW_PIN, RS_PIN);
const uint8_t disp_width  = LCD_WIDTH, 
              disp_height = LCD_HEIGHT;
const uint8_t middle_X = (disp_width / 2),
              middle_Y = (disp_height / 2);
bool displayFlag = false;
const char* MENU_BUTTONS[] = {"PLAY", "GUIDE", "STATS", "RANKS", "CONFIG"};
unsigned long last_lock_ms = 0;
unsigned int last_delay = 0;
// —————— global vars ————————————————————— //



// |————————————————————————————————————————————| //
// |————| MODIFIED U8g2 |———————————————————————| //

void Animate_Intro() 
{
  const uint8_t duration = 5,
                bitmap_height = 28,
                max_i = 100;
  if (GetPageNum() == Page::TITLE) {
    for (uint8_t i = 0; i < max_i; i++) {
      const float alpha = (i / max_i);
      const float t = 1 - sqrt(1 - alpha);
      const uint8_t f_x = map(t * max_i, 0, max_i, 0, bitmap_height); 
      const uint8_t pos_X = 15, img_width = 98,
                    pos_Y = (disp_height - (14 + (bitmap_height * f_x))),
                    img_height = (f_x + 1);
      screen.drawXBMP(pos_X, pos_Y, img_width, img_height, title_img);
      delay((duration / 2) * t);
    }
  }
}

void Init_LCD()
{
  if (!screen.begin()) {
    Serial.println("LCD failed to initialize.");
    while (1);
  }
  screen.setFontRefHeightText();
  screen.setFontPosTop();
  Animate_Intro();
}

void SmallFont() { screen.setFont(u8g2_font_tiny5_tr); }
void BoldFont() { screen.setFont(u8g2_font_helvB08_tr); }
void SetColorMode(LCDColor pte) { screen.setDrawColor(static_cast<uint8_t>(pte)); }
void ShowNav(const uint8_t* xbmp, uint8_t x, uint8_t w) { screen.drawXBMP(x, NAV_Y_POS_OFFSET, w, NAV_XBMP_HEIGHT, xbmp); }
bool Flashing(double i) { return (millis() % (long)(i * 1E3)) < (i * 0.5E3); }
void StraightLine(const uint8_t h, const uint8_t padding) { screen.drawLine(padding, h, (disp_width - (padding + 1)), h); }
void Line(const uint8_t x1, const uint8_t y1, const uint8_t x2, const uint8_t y2) { screen.drawLine(x1, y1, x2, y2); }
u8g2_uint_t MidPt(u8g2_uint_t pos1, u8g2_uint_t pos2) { return (pos1 - pos2) / 2; }

void ShowLogo(const uint8_t* xbmp, uint8_t w, uint8_t h)
{ 
  SetColorMode(LCDColor::WHITE);
  StraightLine(2, 2);
  StraightLine(4, 4);
  SetColorMode(LCDColor::BLACK);
  screen.drawBox(0, 0, (w + 4), (h + 4));
  SetColorMode(LCDColor::WHITE);
  screen.drawXBMP(2, 2, w, h, xbmp);
}

void BevelBox(uint8_t x, uint8_t y, uint8_t w, uint8_t h)
{
  screen.drawBox((x + 1), y, (w - 2), h);
  screen.drawBox(x, (y + 1), w, (h - 2));
}

void CenterText(int8_t x, int8_t y, const char* str)
{
  // assume x & y are origin (0,0) at center (64,32).
  const uint8_t string_width  = screen.getStrWidth(str), 
                string_height = screen.getMaxCharHeight();
  const uint8_t center_X = MidPt(disp_width, string_width), 
                center_Y = MidPt(disp_height, string_height);
  screen.drawStr((center_X + x), center_Y + (string_height / 3) + y, str);
}

// Creates a text label with a subtitle and target value,  often for in - game tracking
// or just to display the timer (jndicating loss or win for the game).
void TrackerText(const char* subttl, const char* str)
{
  BoldFont();
  const uint8_t char_height = screen.getMaxCharHeight();
  screen.drawStr(2, disp_height - (char_height), str);
  SmallFont();
  const uint8_t nH = screen.getMaxCharHeight();
  screen.drawStr(2, disp_height - (char_height + nH), subttl);
}

// Shorthand version of the u8g2.drawTriangle() with three
// int arrays as coordiante parameters.
void MakeArrow(uint8_t pt1[2], uint8_t pt2[2], uint8_t pt3[2])
{
  screen.drawTriangle(
    pt1[0], pt1[1],  
    pt2[0], pt2[1],  
    pt3[0], pt3[1]);
}

void BigText(uint8_t poX, uint8_t poY, const char* str)
{
  BoldFont();
  // const int char_height = screen.getMaxCharHeight();
  // const uint8_t string_width = screen.getStrWidth(str), 
  //               center_X = MidPt(disp_width, string_width);
  screen.drawStr(poX, poY, str);
}

void SmallText(uint8_t poX, uint8_t poY, const char* str)
{
  SmallFont();
  const uint8_t char_height = screen.getMaxCharHeight();
  screen.drawStr(poX, (poY - char_height), str);
}

// Creates a text label with string centered on top of the display.
void TopCenterText(const char* str)
{
  SmallFont();
  const uint8_t char_width = screen.getStrWidth(str), 
                char_height = (screen.getMaxCharHeight() / 2) + 2;
  const uint8_t center_X = MidPt(disp_width, char_width);
  SetColorMode(LCDColor::BLACK);
  const uint8_t box_x = (center_X - 2),
                box_y = 0,
                box_width = (char_width + 4),
                box_height = (char_height + 3);
  screen.drawBox(box_x, box_y, box_width, box_height);
  SetColorMode(LCDColor::WHITE);
  SmallText(center_X, char_height + 3, str);
}

void PositionSub(const char* str, TextPos pos)
{
  const bool right = ((pos == TextPos::TOP_RIGHT) 
                   || (pos == TextPos::BTM_RIGHT)), 
             down  = ((pos == TextPos::BTM_LEFT)  
                   || (pos == TextPos::BTM_RIGHT));
  SmallFont();
  const uint8_t char_width  = screen.getStrWidth(str), 
                char_height = screen.getMaxCharHeight();
  const uint8_t x = right ? ((disp_width) - (char_width + 2)) : 2, 
                y = down  ? (disp_height - 1)                 : (char_height + 1);
  SetColorMode(LCDColor::BLACK);
  const uint8_t box_x = (x - 2),
                box_y = down ? (disp_height - (char_height + 1)) : 0,
                box_width = (char_width + 4),
                box_height = (char_height + 1);
  screen.drawBox(box_x, box_y, box_width, box_height);
  SetColorMode(LCDColor::WHITE);
  SmallText(x, y, str);
}

// |————| MODIFIED U8g2 |———————————————————————| //
// |————————————————————————————————————————————| //



// |————————————————————————————————————————————| //
// |————| DISPLAY FUNCTIONS |———————————————————| //

bool OnPopup() { return displayFlag; }

void NavigateEntry(const Entry entries[])
{
  SmallFont();
  const uint8_t max_display = 5;
  const uint8_t v_pos = GetVerticalPos();

  // Changing display ranges
  const bool outside_bounds = (v_pos >= max_display);
  const uint8_t stats_min = (outside_bounds ? (v_pos - (max_display - 1)) : 0),
                stats_max = (outside_bounds ? (v_pos + 1)                 : max_display);

  // Display text horizontal positioning
  const uint8_t left_side  = (middle_X - 8),
                right_side = (middle_X + 4); // used later for displaying scores

  // Display text vertical positioning
  const uint8_t height_spacing = 1,
                char_height = ((screen.getMaxCharHeight() * 3) / 4),
                vert_spacing = ((char_height + 2) + height_spacing),
                total_height = (max_display * vert_spacing),
                center_Y = MidPt(disp_height, total_height);

  uint8_t cur_Y = center_Y;
  for (uint8_t i = stats_min; i < stats_max; i++) {
    const int8_t diff = (i - v_pos);
    const bool match = (diff == 0);     

    // ——————— entry key display —————————————— //
    const char* c = entries[i].key;
    const uint8_t str_width = screen.getStrWidth(c),
                  pos_X1 = (left_side - str_width);
    if (match) {
      const uint8_t padding_X = 12;
      const uint8_t box_width = (disp_width - (padding_X * 2)), 
                    box_height = (char_height + 2);
      BevelBox(padding_X, cur_Y, box_width, box_height);
      SetColorMode(LCDColor::BLACK);
    }
    char padded[16];
    snprintf(padded, sizeof(padded), "[%s]:", c);
    screen.drawStr(pos_X1, cur_Y, padded);
    // ——————— entry key display —————————————— //

    // ——————— entry value display —————————————— //
    const EntryType entry_type = entries[i].type;
    char val_str[16];
    const char* val_ptr;
    switch (entry_type) {
      case EntryType::_INT: {
        snprintf(val_str, sizeof(val_str), "%lu", entries[i].data.value);
        val_ptr = val_str;
      } break;
      case EntryType::_STRING: {
        val_ptr = entries[i].data.str;
      } break;
      default: break;
    }
    const uint8_t pos_X2 = right_side;
    screen.drawStr(pos_X2, cur_Y, val_ptr);
    // ——————— entry value display —————————————— //

    cur_Y += vert_spacing;
    SetColorMode(LCDColor::WHITE);
  }
}

// Displays to LCD the current options of a
// row of buttons to press on confirm.
void NavigateSelect(size_t maximum, const char* selects[])
{
  screen.setFont(u8g2_font_tiny5duo_te);

  const uint8_t box_height      = 8,
                height_spacing  = 7;

  const uint8_t arrow_padding   = 4, 
                arrow_spacing   = 8, 
                arrow_thickness = 4;

  for (uint8_t i = 0; i < maximum; i++) {
    const uint8_t v_pos = GetVerticalPos();
    const char* c = selects[i];
    const int8_t diff = (i - v_pos);
    const bool match = (diff == 0); // if index matches current option
    int8_t pos = (height_spacing * diff);
    if (abs(diff) > 2) continue; // omit further options until 2 positions closer to index
    const bool below_index = (diff > 0); // pos starts from top to bottom; checking if item is below selected index
    pos = !match ? (below_index ? (pos + 1) : (pos - 2)) : pos; // spacing from matching index
    if (match) {
      const uint8_t box_width = screen.getStrWidth(c) + arrow_padding;
      const uint8_t arrow_back_h_pos = MidPt(disp_width, 0) - (box_width / 2) - arrow_spacing, 
                    mid_arrow_height = MidPt(disp_height, 0);
      screen.drawTriangle(arrow_back_h_pos,                   mid_arrow_height - (box_height / 2),   // top back
                          arrow_back_h_pos,                   mid_arrow_height + (box_height / 2),   // bottom back
                          arrow_back_h_pos + arrow_thickness, mid_arrow_height);                     // pointy tip
      // box dimensions
      BevelBox(MidPt(disp_width, box_width), 
               MidPt(disp_height, box_height),
               box_width, 
               box_height);
      SetColorMode(LCDColor::BLACK);
    }
    CenterText(0, pos, c);
    SetColorMode(LCDColor::WHITE);
  }
}

// Displays to LCD the current character
// selection in the main game.
void NavigateCharacter()
{
  screen.setFont(u8g2_font_logisoso16_tr);
  const uint8_t wordLen = GetWordLength();
  const uint8_t char_width  = ((screen.getMaxCharWidth() * 2) / 3),  // char width
                char_height = screen.getMaxCharHeight();             // char height
  const uint8_t nSpaces = (wordLen - 1),  // # spaces in between letters
                spacing = LCD_CHAR_SPACING; // how big the space between letters should be (in pixels)
  const uint8_t total_width = (char_width * wordLen) + (nSpaces * spacing); // total width
  const uint8_t center_X = MidPt(disp_width,  total_width),   // center x string offset
                center_Y = MidPt(disp_height, char_height); // center y string offset
  uint8_t current_X = center_X;
  for (uint8_t i = 0; i < wordLen; i++) {
    char c = arrangement[i];
    bool match = (i == GetHorizontalPos()), 
         noExist = (c == '\0');
    c = (noExist ? ' ' : c);
    if (match && Flashing(1)) {
      // screen.drawBox(current_X + 1, center_Y, char_width - 2, char_height);
      // screen.drawBox(current_X, center_Y + 1, char_width, char_height - 2);
      BevelBox(current_X, center_Y, char_width, char_height);
      SetColorMode(LCDColor::BLACK);
    }
    screen.drawGlyph(current_X, center_Y + 2, c);
    screen.drawGlyph(current_X, center_Y + 4, '_');
    current_X += (char_width + spacing);
    SetColorMode(LCDColor::WHITE);
  }
}

// Displays to LCD the in - game information
// on center top of the display (gamemode/difficulty).
void DisplayDifficulty()
{
  const char* list[] = {"WORDLE", "SPEED", "DEATHMATCH"};
  char selected[disp_width / 4];
  const uint8_t i = static_cast<uint8_t>(GetMode()); // index of current gamemode
  snprintf(selected, sizeof(selected), "< %s >", list[i]);
  TopCenterText(selected);
}

// Displays to LCD the running
// in - game timer.
void DisplayTimer()
{
  if (TimeRunning()) {
    const uint8_t mins = GetMinutes(), 
                  secs = GetSeconds();
    BoldFont();
    char time_buffer[16]; // current string displaying time
    const bool clock_format = (CurrentTimeFormat() == TimeFormat::CLOCK);
    if (mins > 0) { sprintf(time_buffer, clock_format ? "%2d:%02d" : "%dm %02ds", mins, secs); }
    else          { sprintf(time_buffer, clock_format ? "0:%02d" : "%ds", secs); }
    TrackerText("time", time_buffer);
  }
}

// Displays to LCD the lower - right
// HUD in the main game,  for progress status.
void DisplayProgress()
{
  SmallFont();
  // const int char_heighteight = screen.getMaxCharHeight();
  // int char_widthidth;
  char footer[16];
  if (CheckMode(Gamemode::SPEED)) {

  }
  
  else if (CheckMode(Gamemode::DEATHMATCH)) {

  }
  
  else {
    const uint32_t max_g = GetGuessLimit(), 
                  current_g = GetWrongGuesses();
    snprintf(footer, sizeof(footer), "%" PRIu32 "/%" PRIu32, current_g, max_g);
    TrackerText("guesses", footer);
  }

  if (CheckDiff(Difficulty::ENDLESS)) {
    const uint32_t correct_g = GetCorrectGuesses();
    snprintf(footer, sizeof(footer), "%" PRIu32" correct", correct_g);
    PositionSub(footer, TextPos::BTM_RIGHT);
  }
}

void DisplaySecretWord()
{
  const char* str = "THE WORD IS ";
  void* sc = GetSecretWord();
  SecretWord* sec = (SecretWord*)sc;
  SmallFont(); const uint8_t char_width = screen.getStrWidth(str);
  BoldFont(); const uint8_t char_width2 = screen.getStrWidth(sec->key);
  const uint8_t char_height2 = screen.getMaxCharHeight(),
                total_width = (char_width + char_width2),
                center_X = MidPt(disp_width, total_width),
                pos_Y = (disp_height - 8);
  SmallFont(); screen.drawStr(center_X, (pos_Y - (char_height2 - (char_height2 / 4))), str);
  BoldFont(); screen.drawStr((center_X + char_width), (pos_Y - char_height2), sec->key);
}

void DisplayPopup()
{
  if (OnPopup()) {
    if (!CheckStatus(GameState::PLAYING)) {
      const uint8_t gameover_pos_X =  9, gameover_width = 108,
                    youwin_pos_X   = 23, youwin_width   = 81;
      const bool endless  = CheckDiff(Difficulty::ENDLESS), 
                 has_won  = CheckStatus(GameState::WON), 
                 gameover = (!has_won || endless);
      const uint8_t x     = (gameover ? gameover_pos_X : youwin_pos_X), 
                    width = (gameover ? gameover_width : youwin_width);
      screen.drawXBMP(x, 8, width, 34, (gameover ? gameover_img : youwin_img));
      DisplaySecretWord();
    } else {
      StraightLine(2, 2);
      StraightLine(4, 4);
      screen.drawXBMP(2, 51, (disp_width - 4), 11, loadingImg); // loading screen
    }
  }
}

void SetDisplayFlag(bool toggle)
{
  displayFlag = toggle;
}

// |————| DISPLAY FUNCTIONS |———————————————————| //
// |————————————————————————————————————————————| //



// |————————————————————————————————————————————| //
// |————| SCREEN LOCKING |——————————————————————| //

// Resets the lock time under a new (del) duration.
void UpdateLockTime(int del) 
{
  last_lock_ms = millis();
  last_delay = del;
}

// Displays the prompt to the LCD for (prompt_delay) seconds.
void AuthorPrompt(int prompt_delay) 
{
  if (!OnPopup()) { 
    SetDisplayFlag(true);
    UpdateLockTime(prompt_delay);
  }
}

// Deactivates the buttons for (lock_delay) seconds.
void SetLock(int lock_delay) 
{
  if (!OnLocked()) {
    LockButtons(true);
    UpdateLockTime(lock_delay);
  }
}

// Flag function ofr button-locking that runs until duration has reached.
void OnLockWait() 
{
  const unsigned long ms = millis(), 
                      diff_ms = (ms - last_lock_ms);
  if (diff_ms > TO_SECONDS(last_delay)) {;
    if (OnPopup()) { SetDisplayFlag(false); } // locking the game
    else if (OnLocked()) { LockButtons(false); } // locking the buttons
  }
}

// |————| SCREEN LOCKING |——————————————————————| //
// |————————————————————————————————————————————| //


// |————————————————————————————————————————————| //
// |————| CONVERSION FUNCTIONS |————————————————| //

// Converts the Gamemode enum to a string.
const char* ModeToString(Gamemode mode)
{
  switch (mode) {
    case Gamemode::REGULAR    : return "WORDLE";
    case Gamemode::SPEED      : return "SPEED";
    case Gamemode::DEATHMATCH : return "DEATHMATCH";
    default: return "NONE";
  }
}

// Converts the Difficulty enum to a string.
const char* DiffToString(Difficulty diff)
{
  switch (diff) {
    case Difficulty::NORMAL   : return "EASY";
    case Difficulty::MODERATE : return "MODERATE";
    case Difficulty::EXPERT   : return "EXPERT";
    case Difficulty::HARDCORE : return "HARDCORE";
    case Difficulty::ENDLESS  : return "ENDLESS";
    default: return "NONE";
  }
}

// |————| CONVERSION FUNCTIONS |————————————————| //
// |————————————————————————————————————————————| //



// |————————————————————————————————————————————| //
// |————| PAGE FUNCTIONS |——————————————————————| //

// Displays the program title page to the LCD.
void LCD_Title()
{
  const char* str = "PRESS [BLUE] TO PLAY";
  screen.drawXBMP(15, 14, 98, 28, title_img);
  SmallFont();
  const uint8_t char_height = (screen.getMaxCharHeight()/2), 
                char_width  = screen.getStrWidth(str);

  if (Flashing(1.2)) {
    screen.drawStr(MidPt(disp_width, char_width), 
      (disp_height - (char_height + 5)), str);
  }
}

// Displays the menu selection to the LCD.
void LCD_Menu()
{
  ShowLogo(menu_logo, 36, 7);
  NavigateSelect(LENG(MENU_BUTTONS), MENU_BUTTONS);

  if (Flashing(1.2)) { 
    ShowNav(ttl_nav,    2, 26);
    ShowNav(cnfrm_nav, 87, 39);
  }
}

// Displays the gamemode menu after LCD_Menu().
void LCD_Gamemode()
{
  const char* gamemode_list[] = {
    ModeToString(Gamemode::REGULAR), 
    ModeToString(Gamemode::SPEED), 
    ModeToString(Gamemode::DEATHMATCH)
  };
  const uint8_t amount = static_cast<uint8_t>(Gamemode::numGamemodes);
  NavigateSelect(amount, gamemode_list);
  StraightLine(2, 2);
  StraightLine(4, 4);
  // PositionSub("1/2 - SELECT GAMEMODE", TextPos::TOP_LEFT);
  TopCenterText("[1/2] SELECT GAMEMODE");

  if (Flashing(1.2)) { 
    ShowNav(return_nav, 2, 35);
    ShowNav(cnfrm_nav, 87, 39);
  }
}

// Displays the difficulty menu after LCD_Gamemode().
void LCD_Difficulty()
{
  const char* diff_list[] = {
    DiffToString(Difficulty::NORMAL),
    DiffToString(Difficulty::MODERATE),
    DiffToString(Difficulty::EXPERT),
    DiffToString(Difficulty::HARDCORE),
    DiffToString(Difficulty::ENDLESS)
  };
  const uint8_t amount = static_cast<uint8_t>(Difficulty::numDiffs);
  NavigateSelect(amount, diff_list);
  StraightLine(2, 2);
  StraightLine(4, 4);
  // PositionSub("2/2 - SELECT DIFFICULTY", TextPos::TOP_LEFT);
  TopCenterText("[2/2] SELECT DIFFICULTY");

  if (Flashing(1.2)) {
    ShowNav(return_nav, 2, 35);
    ShowNav(cnfrm_nav, 87, 39);
  }
}

// Displays the current game statistics to the LCD.
void LCD_Game()
{
  NavigateCharacter();
  DisplayDifficulty();
  DisplayTimer();
  DisplayProgress();
  if (OnLocked()) {
    SmallFont();

    if (!GetLastWordValid()) {
      const char* txt = "! INVALID !";
      const uint8_t char_width  = screen.getStrWidth(txt), 
                    char_height = screen.getMaxCharHeight();
      SmallText(MidPt(disp_width, char_width), 
                disp_height - (char_height + 2), 
                txt);
    }
    
    // Displays the indicators as symbols.
    else {

    }
  }
}

// Displays the guide navigation page to the LCD.
void LCD_GuidePage()
{
  const uint8_t num_pages = NUM_GUIDE_PAGES;
  ShowLogo(guide_logo, 34, 9);
  char footer[16];
  snprintf(footer, 
    sizeof(footer), 
    "PAGE %d OF %d", 
    (GetHorizontalPos() + 1), 
    num_pages);
  PositionSub(footer, TextPos::TOP_RIGHT);

  if (Flashing(1.2)) { 
    ShowNav(seek_nav,   2, 33);
    ShowNav(exit_nav, 103, 23);
  }
}

// Displays the local statistics page to the LCD.
void LCD_StatsPage()
{
  ShowLogo(stats_logo, 41, 7);
  const uint32_t total_rounds = GetTotalRounds();
  const bool in_history_page = (GetHorizontalPos() > 0),
             has_rounds = (total_rounds > 0);
  PositionSub(in_history_page ? "HISTORY" : "LOCAL", TextPos::TOP_RIGHT);
  if (in_history_page) {
    if (has_rounds) {
      const uint8_t v_pos = GetVerticalPos();
      const uint8_t max_to_display = 5,
                    height_spacing = 1;
      const bool outside_bounds = (v_pos >= max_to_display);
      const uint8_t recs_min = (outside_bounds ? (v_pos - (max_to_display - 1)) : 0),
                    recs_max = (outside_bounds ? (v_pos + 1)                    : max_to_display);
      const uint8_t left_side_padding = 2,
                    left_side = (disp_width / 6);
      screen.setFont(u8g2_font_tiny5duo_te);
      const uint8_t char_height = ((screen.getMaxCharHeight() - 3) / 2),
                    vert_spacing = ((char_height + 1) + height_spacing),
                    total_height = (max_to_display * vert_spacing),
                    center_Y = MidPt(disp_height, total_height) + 1;
      uint8_t cur_Y = center_Y;
      for (uint8_t i = recs_min; i < recs_max; i++) {
        if (i >= total_rounds) break;
        const int8_t diff = (i - v_pos);
        const bool match = (diff == 0);
        char val_str[3];
        snprintf(val_str, sizeof(val_str), "%d", (i + 1));
        const uint8_t str_width = screen.getStrWidth(val_str);
        const uint8_t pos_X1 = (left_side_padding);
        const uint8_t pos_X2 = (MidPt(left_side, str_width));
        if (match) {
          const uint8_t pos_X3 = (left_side_padding + left_side);
          BevelBox(pos_X1, cur_Y, left_side - 2, (char_height + 1));
          Line(pos_X3, cur_Y, pos_X3, cur_Y + char_height);
          SetColorMode(LCDColor::BLACK);
        }  
        screen.drawStr(pos_X2, cur_Y, val_str);
        cur_Y += vert_spacing;
        SetColorMode(LCDColor::WHITE);
      }
      SmallFont();
    } else {
      const char* error_txt = "NO RECORDS YET";
      const uint8_t str_width = screen.getStrWidth(error_txt);
      screen.drawFrame((MidPt(disp_width, str_width) - 2), 
        MidPt(disp_height, 5), (str_width + 4), 9);
      CenterText(0, 0, error_txt);
    }
  }
  
  else {
    const uint32_t total_endless = GetTotalEndless(),
                   total_won = GetTotalWon(),
                   filtered_rounds = (total_rounds - total_endless),
                   total_lost = (filtered_rounds - total_won);
    const uint32_t total_guesses = GetTotalGuesses(),
                   total_crrt = GetTotalCorrect(),
                   total_wrng = (total_guesses - total_crrt);
    const uint8_t float_padding = 2;
    char ratio_buffer[4 + float_padding];
    const Entry list[] = {
      MakeEntry("ROUNDS" , total_rounds),
      MakeEntry("WINS"   , total_won),
      MakeEntry("LOSSES" , total_lost),
      MakeEntry("ENDLESS", total_endless),
      MakeEntry("RATIO"  , dtostrf((total_lost <= 0) // this is excluding endless rounds for obvious reasons.
                                ? total_won 
                                : (total_won / total_lost), 0, float_padding, ratio_buffer)),
      MakeEntry("GUESSES", total_guesses),
      MakeEntry("CORRECT", total_crrt),
      MakeEntry("WRONG"  , total_wrng)
    };
    NavigateEntry(list);
  }

  if (Flashing(1.2)) { 
    ShowNav(exit_nav, 103, 23);
    if (!in_history_page || (in_history_page && has_rounds)) {
      ShowNav(stat_nav,   2, 31);
    }
    if (!in_history_page) { 
      ShowNav(history_nav, 51, 38);
    } else {
      ShowNav(local_nav, (51 - 5), 29);
    }
  }
}

// Displays the ranks navigation page to the LCD.
void LCD_RanksPage()
{
  ShowLogo(ranks_logo, 39, 7);

  if (Flashing(1.2)) {
    ShowNav(list_nav,   2, 29);
    ShowNav(stat_nav,  41, 31);
    ShowNav(exit_nav, 103, 23);
  }
}

// Displays the configuration page to the LCD.
void LCD_ConfigPage()
{
  ShowLogo(config_logo, 41, 9);

  if (Flashing(1.2)) { 
    ShowNav(seek_nav,   2, 33);
    ShowNav(exit_nav, 103, 23);
  }
}

// Displays the game results page to the LCD.
void LCD_Results()
{
  void* sc = GetSecretWord();
  SecretWord* sec = (SecretWord*)sc;
  char time_buffer[16];
  const Entry list[] = {
    MakeEntry("ROUND"  , (GetTotalRounds() + 1)),
    MakeEntry("MODE"   , ModeToString(GetMode())),
    MakeEntry("DIFF"   , DiffToString(GetDiff())),
    MakeEntry("GUESSES", GetLocalGuesses()),
    MakeEntry("TIME"   , TimePocketString(
      time_buffer, sizeof(time_buffer), 
      TimeConvertSeconds(AttainStopwatch()))),
    MakeEntry("WORD"   , sec->key),
    MakeEntry("WON?"   , CheckStatus(GameState::WON) ? "YES" : "NO"),
  };
  NavigateEntry(list);
  StraightLine(2, 2);
  StraightLine(4, 4);
  PositionSub("RESULTS", TextPos::TOP_LEFT);

  if (Flashing(1.2)) { 
    ShowNav(stat_nav,   2, 31);
    ShowNav(exit_nav, 103, 23);
  }
}

// Automatically updates the LCD ST7920.
void Navigate_LCD()
{
  if (OnPopup()) {
    DisplayPopup();
  } else {
    // displays the contents of the page 
    // to the LCD by the page number.
    switch (GetPageNum()) {
      // Main title //
      case Page::TITLE:           LCD_Title(); break;

      // Menu directory //
      case Page::MAIN_MENU:       LCD_Menu();       break;
      case Page::GUIDE:           LCD_GuidePage();  break;
      case Page::STATS:           LCD_StatsPage();  break;
      case Page::RANKS:           LCD_RanksPage();  break;
      case Page::CONFIG:          LCD_ConfigPage(); break;

      // Main game directory //
      case Page::GAMEMODE_SELECT: LCD_Gamemode();   break;
      case Page::DIFF_SELECT:     LCD_Difficulty(); break;
      case Page::GAME:            LCD_Game();       break;
      case Page::RESULTS:         LCD_Results();    break;

      default: break;
    }
  }
}

// |————| PAGE FUNCTIONS |——————————————————————| //
// |————————————————————————————————————————————| //