#include "raylib.h"
#include "raymath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

Texture2D fafaFrames[2];
int currentFrame = 0;
float animTimer = 0.0f;
const float stepInterval = 0.15f; // Seconds per step (lower = faster legs)

const int screenWidth = 800;
const int screenHeight = 600;
Vector2 player;
float scale = 0.18f;
float speed = 200.0f;

constexpr float worldSize = 4000;
constexpr Vector2 cabin = {worldSize / 2, worldSize / 2};
constexpr float safeRadius = 250;
constexpr int totalDays = 3, managerDay = totalDays - 1;
constexpr int firstNightSpirits = 5, maxSpirits = firstNightSpirits + totalDays - 1;
constexpr float spiritBulletSpeed = 180.f, spiritReload = 4.f, volleyInterval = 1.2f;
Camera2D camera = {}, ui = {};
Texture2D thinkLeft, thinkRight, bottom;
float uiHalfW = 400, uiHalfH = 300;
constexpr Vector2 cabinCenter = {cabin.x, cabin.y - 85};
constexpr int huntGoal = 3;

float thoughtTime = 0;

void ResizeView(Vector2 focus)
{
    float w = std::max(1, GetScreenWidth()), h = std::max(1, GetScreenHeight());
    ui.offset = {w / 2, h / 2};
    ui.target = {400, 300};
    ui.zoom = std::min(w / screenWidth, h / screenHeight);
    uiHalfW = w / (2 * ui.zoom);
    uiHalfH = h / (2 * ui.zoom);
    camera.offset = ui.offset;
    // Window dimensions determine scale. Walking only changes the camera target.
    camera.zoom = std::max({ui.zoom, w / worldSize, h / worldSize});
    float halfWidth = w / (2 * camera.zoom);
    float halfHeight = h / (2 * camera.zoom);
    camera.target = {Clamp(focus.x, halfWidth, worldSize - halfWidth),
                     Clamp(focus.y, halfHeight, worldSize - halfHeight)};
}
bool Visible(Vector2 pos, float pad)
{
    return std::abs(pos.x - camera.target.x) < camera.offset.x / camera.zoom + pad &&
           std::abs(pos.y - camera.target.y) < camera.offset.y / camera.zoom + pad;
}

Texture2D house, tree, grass, wind;
constexpr float hintDelay = 1.0f;
float idleSeconds = 0;

enum class State
{
    Menu,
    Intro,
    MorningChat,
    ManagerChat,
    Evening,
    Ending,
    Playing,
    Pause,
    Help,
    Dead,
    Won
};
State state = State::Playing;
constexpr float shotRange = 320, nightLength = 120, wrongCost = 15;
int day = 1;
float remaining = nightLength, penalty = 0;
bool expired = false;
std::string todayKey, gateKey;
Texture2D lower[26], board, bubbleLeft, bubbleRight, keyBox, dayBox;
constexpr int letterCount = 50;
struct Letter
{
    char value;
    Vector2 pos;
    bool taken = false;
};
struct Spirit
{
    Vector2 pos;
    float reload;
    bool alive = true;
};
struct Shot
{
    Vector2 pos, velocity;
    bool hostile;
    float distanceLeft = shotRange;
};
std::vector<Spirit> spirits;
std::vector<Shot> shots;
std::vector<Letter> letters;
std::string password, progress;
Texture2D alphabet[26], enemyArt, bullet, spiritBullet, deadArt, gameArt, overArt;
Vector2 aim = {1, 0};
bool mouseAim = false;
float reload = 0;
bool awakened = false;

enum class Stage
{
    Brief,
    Leave,
    Gather,
    Return,
    Letters,
    Deliver,
    Dusk
};
Stage stage = Stage::Brief;
int selection = 0;
constexpr float morningLimit = 60;
float morningLeft = morningLimit, duskStart = 0;
int huntTarget()
{
    return day == managerDay ? 0 : huntGoal;
}
struct Supplies
{
    bool water = false, wood = false, visited = false;
    int ducks = 0, deer = 0;
    bool huntingDone() const
    {
        return ducks >= huntTarget() && deer >= huntTarget();
    }
    bool complete() const
    {
        return water && wood && huntingDone() && (day != managerDay || visited);
    }
} bag;
Texture2D managerArt, officeArt, keysArt, creditsArt, vignette;
constexpr Vector2 office = {365, worldSize - 250}, manager = {office.x + 70, office.y + 60};
bool DayRun()
{
    return stage == Stage::Gather || stage == Stage::Return;
}

bool Night()
{
    return stage == Stage::Letters;
}
float clockTime = 0, sceneTime = 0, rejection = 0;
struct Line
{
    int fifi; // 0 FAFA, 1 Fifi, 2 forest manager
    const char *a, *b = "", *c = "";
};
constexpr Line opening[] = {{false, "Remember how you", "always wanted to live", "deep in the forest?"},
                            {false, "So I bought us", "this little cabin!"},
                            {true, "Ohhh, Fafa!", "Thank you so much!"},
                            {false, "It cost less than", "our last sofa."},
                            {true, "Wow, really?", "How is that possible?"},
                            {false, "I know a guy", "who knows a guy", "who knows another guy!"},
                            {true, "Still, a cabin this", "nice at that price?", "There has to be a catch!"},
                            {false, "Well, the clearing", "needs a password", "to get in or out."},
                            {true, "Please tell me", "you have it."},
                            {false, "The seller gave me", "the letters.", "Forestcabin."},
                            {true, "What else did", "he tell you?"},
                            {false, "Just some stories", "about the woods."},
                            {true, "Those lights...", "They're moving."},
                            {false, "Oh.", "He wasn't joking."},
                            {true, "WHO WASN'T", "JOKING?!"},
                            {false, "Quick, Fifi!", "Get inside!"},
                            {false, "Look! They won't", "come near the clearing."},
                            {false, "As long as we stay", "inside the ring,", "we're safe."},
                            {true, "How long does that", "password last?"},
                            {false, "Through tomorrow.", "Then it changes", "every morning."},
                            {true, "Where do we get", "the next one?"},
                            {false, "The letters show up", "in the woods at night."},
                            {true, "With those things", "out there?"},
                            {false, "I'll figure it out", "tomorrow, love."},
                            {false, "Look, honey!", "The monsters are gone!"},
                            {true, "Really?"},
                            {false, "Yeah! I think", "they only come out", "at night."},
                            {true, "Oh, what a relief!"},
                            {false, "We can get everything", "we need while", "the sun's up!"},
                            {true, "Thank God!"}};
constexpr const char *greetings[totalDays][2] = {
    {"Fafa, could you", "grab the bucket?"},
    {"Honey...", "Got a minute?"},
    {"Last morning", "here, love."}};
const std::vector<Line> mornings[totalDays] = {
    {{false, "Need some water?"},
     {true, "Please. And while", "you're out..."},
     {true, "Could you get three", "ducks, three deer", "and some firewood?"},
     {false, "All in one trip?"},
     {true, "Unless you fancy", "walking back and", "forth all day."}},
    {{false, "Sure, love.", "What's up?"},
     {true, "We've got plenty", "of meat left over", "from yesterday."},
     {false, "Oh, thank God."},
     {true, "Just get some water", "and firewood today."},
     {false, "Easy enough."},
     {true, "And while you're out,", "ask the manager if", "he'll buy this place back."},
     {false, "I knew there was", "something else."},
     {true, "His office is at", "the southwest edge", "of the forest."}},
    {{false, "Do we still need", "all that food?"},
     {true, "It's a long walk", "home. I'll cook", "for the trip."},
     {false, "Water, three ducks,", "three deer and", "firewood?"},
     {true, "One last time."}}};
const std::vector<Line> meeting = {{0, "Hey there!"},
                                   {2, "Hey! How are you", "liking the cabin?"},
                                   {0, "It's the worst!"},
                                   {2, "What happened?"},
                                   {0, "A new password", "every morning!"},
                                   {0, "And I have to dodge", "monsters all night", "to get the letters."},
                                   {0, "I barely slept", "last night!"},
                                   {2, "I told you about", "the monsters before", "I sold it to you."},
                                   {0, "I thought you were", "JOKING!"},
                                   {2, "You signed the", "agreement."},
                                   {0, "Nobody reads those!"},
                                   {2, "Didn't you say you", "wanted a little", "adventure?"},
                                   {0, "SHHH! Don't let", "my wife hear that!"},
                                   {2, "She doesn't know?"},
                                   {0, "She's already mad", "I bought the place."},
                                   {0, "I'll tell her you", "never mentioned it.", "Just play along."},
                                   {2, "...You can always", "give me back the keys", "and leave."},
                                   {0, "I CAN?!"},
                                   {2, "Yep."},
                                   {0, "Why didn't you", "tell me sooner?"},
                                   {2, "It's in the agreement."},
                                   {0, "So you'll take", "the cabin back?"},
                                   {2, "Sure. Bring me", "the keys tomorrow", "after sunset."},
                                   {2, "I'll need the next", "morning's password", "too."},
                                   {0, "Can't you get", "that yourself?"},
                                   {2, "Read the agreement."},
                                   {0, "...See you tomorrow."}};
const std::vector<Line> evenings[totalDays] = {
    {{true, "Fafa, look!", "Those must be", "the letters."},
     {true, "How are we going", "to get them past", "the monsters?"},
     {false, "Leave that to me!"},
     {true, "Are you sure?"},
     {false, "Of course!"},
     {false, "...Where did I", "put my gun?"}},
    {{true, "What did he say?"},
     {false, "He'll take it back!", "We can leave", "tomorrow night."},
     {true, "Oh, thank goodness!"},
     {true, "Did he really never", "mention the monsters?"},
     {false, "Not a word."},
     {true, "Then I'll have a", "word with him", "myself."},
     {false, "...I'd better go", "find those letters."}},
    {{true, "Why do you have to", "go out again?"},
     {false, "He wants tomorrow's", "password with the keys."},
     {true, "Can't he collect it", "himself?"},
     {false, "That's what I said!"},
     {true, "And?"},
     {false, "It's in the agreement."},
     {true, "Did you even", "read that thing?"},
     {false, "I'd better get going."}}};
constexpr Line ending[] = {{2, "Ready to head home?"},
                           {1, "Yes! And you really", "should've told us", "about the monsters!"},
                           {2, "But I..."},
                           {0, "..."},
                           {2, "Right.", "My apologies."},
                           {0, "Anyway! Here are", "your keys."},
                           {2, "And the password?"},
                           {0, "Here you go."},
                           {2, "Well, I hope you", "got the adventure", "you wanted!"},
                           {1, "...What adventure?"},
                           {0, "..."},
                           {2, "..."},
                           {0, "Honey, I can explain."}};
constexpr const char *keysFound[totalDays][2] = {{"Got the key!", "Told you I would."},
                                                 {"They're getting", "awfully close."},
                                                 {"Got it, love.", "Let's go see him."}};
constexpr int twilight = 12, indoors = 16, sunrise = 24;
int lineIndex = 0;
float lineTime = 0;
bool Cinematic()
{
    return state == State::MorningChat || state == State::ManagerChat || state == State::Intro ||
           state == State::Evening || state == State::Ending;
}
float Ease(float t)
{
    t = Clamp(t, 0, 1);
    return t * t * (3 - 2 * t);
}
float Transition()
{
    if (state == State::Ending)
        return lineIndex == 0 ? 4.f : lineIndex == 5 ? .9f : 0;
    if (state == State::MorningChat || state == State::ManagerChat)
        return 0;
    if (state == State::Evening)
        return lineIndex == 0 ? 2.6f : 0.f;
    if (lineIndex == twilight)
        return 3.5f;
    if (lineIndex == indoors)
        return 2.1f;
    if (lineIndex == sunrise)
        return 2.8f;
    return 0;
}
bool InCabin()
{
    return state == State::Intro && (lineIndex > indoors || (lineIndex == indoors && lineTime >= 1.6f)) &&
           (lineIndex < sunrise || (lineIndex == sunrise && lineTime < 1.35f));
}
float Darkness()
{
    if (state == State::Ending)
        return 1 - Ease(sceneTime / 3);
    if (state == State::Evening)
        return lineIndex == 0 ? duskStart + (1 - duskStart) * Ease(lineTime / 2.5f) : 1;
    if (state != State::Intro)
    {
        if (DayRun() || stage == Stage::Deliver)
            return Clamp(1.f - morningLeft / morningLimit, 0.f, 1.f);
        return Night() ? 1.f : 0.f;
    }
    if (lineIndex < twilight)
        return .18f;
    if (lineIndex == twilight)
        return .18f + .82f * Ease(lineTime / 2.8f);
    if (lineIndex < sunrise)
        return 1;
    return lineIndex == sunrise ? 1 - Ease(lineTime / 2.7f) : 0;
}
Texture2D windowArt;
struct Animal
{
    Vector2 home, pos;
    bool duck, alive = true, right = false, moving = false;
};
std::vector<Animal> wildlife;
State previousMenu = State::Menu;

bool quitGame = false;
constexpr Vector2 fifi = {2090, 2080}, pond = {2600, 2220}, meadow = {1200, 1700};

Texture2D wife, lake, bucket, emptyBucket, gun, duckLand, duckSwim, deer1, deer2, pnf;

// Store the cropped pond alpha mask at its world size.
Image waterMask = {};
bool OverWater(Vector2 point, float margin = 10)
{
    int x = int(point.x - pond.x + waterMask.width * .5f);
    int y = int(point.y - pond.y + waterMask.height * .5f);
    if (!waterMask.data || x < -margin || y < -margin || x >= waterMask.width + margin ||
        y >= waterMask.height + margin)
        return false;
    for (int i = 0; i <= 8; i++)
    {
        int px = x + (i == 8 ? 0 : int(margin * std::cos(i * PI / 4)));
        int py = y + (i == 8 ? 0 : int(margin * std::sin(i * PI / 4)));
        if (px >= 0 && px < waterMask.width && py >= 0 && py < waterMask.height &&
            GetImageColor(waterMask, px, py).a > 48)
            return true;
    }
    return false;
}
bool AtShore(Vector2 feet)
{
    return OverWater(feet, 36) && !OverWater(feet);
}
Vector2 Feet()
{
    return {player.x + fafaFrames[0].width * scale / 2, player.y + fafaFrames[0].height * scale};
}
void Place(Vector2 feet)
{
    player = {feet.x - fafaFrames[0].width * scale / 2, feet.y - fafaFrames[0].height * scale};
}
struct Plant
{
    Vector2 base;
    float height;
    bool isTree;
    int hits = 0;
};
std::vector<Plant> forest;

Vector2 wifePosition = fifi;
// Three ducks on different points of the shore and three deer by distinct grass patches.
float shoreAngle = 0;
std::vector<Vector2> previousGrass;
void Populate()
{
    wildlife.clear();
    if (!huntTarget())
        return;
    if (day == 1)
        previousGrass.clear();
    shoreAngle += (day == 1 ? GetRandomValue(0, 359) : GetRandomValue(37, 83)) * DEG2RAD;
    for (int i = 0; i < 3; i++)
    {
        float a = shoreAngle + i * 2 * PI / 3;
        Vector2 home = {pond.x + 105 * std::cos(a), pond.y + 68 * std::sin(a)};
        wildlife.push_back({home, home, true});
    }
    std::vector<Vector2> grassSpots;
    for (auto &plant : forest)
        if (!plant.isTree && Vector2Distance(plant.base, cabin) > 480)
            grassSpots.push_back({plant.base.x, plant.base.y - 36});
    for (int i = 0; i < 3; i++)
    {
        Vector2 target = {meadow.x + float(GetRandomValue(-450, 450)), meadow.y + float(i * 340 - 340)};
        float best = worldSize * 3;
        Vector2 home = target;
        for (auto pos : grassSpots)
        {
            bool clear = true;
            for (Vector2 oldHome : previousGrass)
                if (Vector2Distance(pos, oldHome) < 120)
                    clear = false;
            for (auto &a : wildlife)
                if (Vector2Distance(pos, a.pos) < 190)
                    clear = false;
            if (clear && Vector2Distance(target, pos) < best)
            {
                best = Vector2Distance(target, pos);
                home = pos;
            }
        }
        wildlife.push_back({home, home, false});
    }
    previousGrass.clear();
    for (auto &animal : wildlife)
        if (!animal.duck)
            previousGrass.push_back(animal.home);
}

void MoveWildlife(Vector2 center, float dt)
{
    for (auto &a : wildlife)
    {
        if (!a.alive)
            continue;
        Vector2 away = Vector2Subtract(a.pos, center);
        float d = Vector2Length(away);
        Vector2 dir = {};
        float pace = 0;
        if (d <= shotRange)
        {
            dir = d > 0 ? Vector2Normalize(away) : Vector2{1, 0};
            pace = a.duck ? 77 : 108;
        }
        else if (d > shotRange + 45)
        {
            Vector2 back = Vector2Subtract(a.home, a.pos);
            dir = Vector2Normalize(back);
            pace = std::min(50.f, Vector2Length(back) / std::max(.001f, dt));
        }
        a.moving = pace > 1;
        if (a.moving)
            a.right = dir.x > 0;
        Vector2 candidate = Vector2Add(a.pos, Vector2Scale(dir, pace * dt));
        // Never strand hunt targets inside the no-fire zone.
        if (Vector2Distance(candidate, cabin) > safeRadius + 60 && (a.duck || !OverWater(candidate, 28)))
            a.pos = candidate;
        a.pos.x = Clamp(a.pos.x, 50, worldSize - 50);
        a.pos.y = Clamp(a.pos.y, 50, worldSize - 50);
    }
}

namespace Audio
{
enum Cue { Fafa, Fifi, Reject, PickupBell, Fire, Water, Count };
constexpr const char *names[] = {"fafa", "fifi", "barrier", "collect", "shot", "water"};
Sound effects[Count]{};
Music dayTrack{}, nightTrack{};
bool ready = false;
Music *active = nullptr;
float volume = .48f;
int spoken = -1;
void play(Cue cue, float pitch = 1.f)
{
    if (!ready || !IsSoundValid(effects[cue]))
        return;
    SetSoundPitch(effects[cue], pitch);
    SetSoundVolume(effects[cue], cue == Fire ? .24f : cue <= Fifi ? .46f : .65f);
    PlaySound(effects[cue]);
}
void init()
{
    InitAudioDevice();
    if (!IsAudioDeviceReady())
        return;
    ready = true;
    for (int i=0; i<Count; ++i)
        effects[i] = LoadSound(TextFormat("music/%s.wav", names[i]));
    dayTrack = LoadMusicStream("music/morning.ogg");
    nightTrack = LoadMusicStream("music/night.ogg");
    dayTrack.looping = nightTrack.looping = true;
}

Music *score()
{
    if (state == State::Pause || state == State::Help) return active;
    if (state == State::Dead) return nullptr;
    if (state == State::Intro || state == State::Ending || state == State::Evening)
        return Darkness() >= 1.f ? &nightTrack : &dayTrack;
    if (state == State::Playing && (Night() || morningLeft <= 0)) return &nightTrack;
    return &dayTrack;
}

void update(float dt)
{
    if (!ready) return;
    Music *next = score();
    if (next && !IsMusicValid(*next)) next = nullptr;
    if (next != active)
    {
        if (active) StopMusicStream(*active);
        active = next;
        if (active)
        {
            SetMusicVolume(*active, volume);
            PlayMusicStream(*active);
        }
    }
    if (active)
    {
        float gain = state == State::Pause || state == State::Help ? .13f : Cinematic() ? .29f : .48f;
        if (active == &dayTrack && DayRun())
            gain *= Ease(morningLeft / .7f);
        volume += (gain - volume) * std::min(1.f, 9.f * dt);
        SetMusicVolume(*active, volume);
        UpdateMusicStream(*active);
    }
    if (!Cinematic()) spoken = -1;
}
void close()
{
    if (!ready) return;
    for (auto s : effects) if (IsSoundValid(s)) UnloadSound(s);
    for (auto m : {dayTrack,nightTrack}) if (IsMusicValid(m)) UnloadMusicStream(m);
    CloseAudioDevice();
}
}

struct Pickup
{
    Vector2 origin;
    float age;
};
constexpr float flightTime = .72f;
Pickup pickup = {{}, flightTime};

void Gather(Vector2 origin)
{
    pickup = {origin, 0};
    Audio::play(Audio::PickupBell);
}

void DrawPickup(Vector2 target)
{
    if (pickup.age >= flightTime)
        return;
    float t = pickup.age / flightTime;
    Vector2 pos = Vector2Lerp(pickup.origin, target, t * t * (3 - 2 * t));
    pos.y -= 46 * std::sin(t * PI);
    float r = 13 - 6 * t;
    DrawCircleGradient(pos, r * 3.1f, {255, 190, 28, 220}, {255, 178, 0, 0});
    DrawCircleV(pos, r, {255, 170, 12, 255});
    DrawCircleV(pos, r - 2, GOLD);
    DrawCircleV({pos.x - r * .28f, pos.y - r * .3f}, r * .32f, {255, 249, 181, 255});
    DrawCircleLinesV(pos, r + 5 * t, Fade(GOLD, 1 - t));
}

bool Hunt(Vector2 point)
{
    if (stage != Stage::Gather)
        return false;
    for (auto &a : wildlife)
        if (a.alive && Vector2Distance(point, a.pos) < (a.duck ? 28 : 40))
        {
            a.alive = false;
            if (a.duck)
                ++bag.ducks;
            else
                ++bag.deer;
            Gather(a.pos);
            return true;
        }
    return false;
}

// Flood from the edges. Only transparent regions sealed by ink get a fill.
void FillInterior(Image &image, Color fill)
{
    ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    Color *pixels = static_cast<Color *>(image.data);
    int w = image.width, h = image.height;
    std::vector<bool> outside(w * h);
    std::vector<int> queue;
    auto visit = [&](int i) {
        if (!outside[i] && pixels[i].a < 128)
        {
            outside[i] = true;
            queue.push_back(i);
        }
    };
    for (int x = 0; x < w; ++x)
    {
        visit(x);
        visit((h - 1) * w + x);
    }
    for (int y = 0; y < h; ++y)
    {
        visit(y * w);
        visit(y * w + w - 1);
    }
    for (size_t n = 0; n < queue.size(); ++n)
    {
        int i = queue[n];
        if (i % w > 0)
            visit(i - 1);
        if (i % w < w - 1)
            visit(i + 1);
        if (i >= w)
            visit(i - w);
        if (i < w * (h - 1))
            visit(i + w);
    }
    for (int i = 0; i < w * h; ++i)
        if (!outside[i] && pixels[i].a < 255)
        {
            Color ink = pixels[i];
            // Composite the original ink over a lighter wash, preserving partial coverage.
            Color wash = ColorAlphaBlend(fill, {255, 247, 217, 25}, WHITE);
            pixels[i] = ColorAlphaBlend(wash, ink, WHITE);
        }
}

Texture2D LoadArt(const char *path, Color fill = BLANK, int frameHeight = 0, bool ink = false)
{
    Image image = LoadImage(path);
    if (!image.data)
        return {};
    ImageAlphaCrop(&image, 0.01f);
    if (fill.a)
        FillInterior(image, fill);
    if (frameHeight)
        ImageResize(&image, int(std::round(float(image.width) * frameHeight / image.height)), frameHeight);
    if (ink)
    {
        ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        auto pixels = static_cast<Color *>(image.data);
        for (int i = 0; i < image.width * image.height; ++i)
            pixels[i] = {255, 255, 255, pixels[i].a};
    }
    // Downsample the complete ink layer with its fill to retain thin strokes.
    if (image.height > 400)
        ImageResize(&image, int(400.f * image.width / image.height), 400);
    Texture2D texture = LoadTextureFromImage(image);
    UnloadImage(image);
#ifdef __EMSCRIPTEN__
    SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);
#else
    GenTextureMipmaps(&texture);
    SetTextureFilter(texture, TEXTURE_FILTER_TRILINEAR);
#endif
    return texture;
}

// Anchor scenery at ground level so different sizes line up.
void DrawArt(Texture2D texture, Vector2 base, float height, Color tint)
{
    float factor = height / texture.height;
    DrawTextureEx(texture, {base.x - texture.width * factor / 2, base.y - height}, 0, factor, tint);
}

Rectangle PlantBounds(const Plant &plant)
{
    Texture2D texture = plant.isTree ? tree : grass;
    float width = plant.height * texture.width / texture.height;
    return {plant.base.x - width / 2, plant.base.y - plant.height, width, plant.height};
}

void CreateForest()
{
    forest.clear();
    std::vector<Rectangle> occupied;
    // Reserve trees first, then fit grass in the gaps, including across cell borders.
    for (bool isTree : {true, false})
        for (int y = 0; y < worldSize; y += 160)
            for (int x = 0; x < worldSize; x += 160)
                for (int i = 0; i < (isTree ? 1 : 4); ++i)
                {
                    float h = isTree ? GetRandomValue(90, 145) : GetRandomValue(12, 28);
                    Vector2 pos = {float(x + GetRandomValue(25, 135)), float(y + GetRandomValue(40, 155))};
                    Plant plant = {pos, h, isTree};
                    Rectangle bounds = PlantBounds(plant);
                    bounds.x -= 3;
                    bounds.y -= 3;
                    bounds.width += 6;
                    bounds.height += isTree ? 14 : 6; // Include the trunk shadow.
                    if (CheckCollisionRecs(bounds, {1910, 2220, 200, 230}) ||
                        CheckCollisionCircleRec(office, 220, bounds) ||
                        CheckCollisionCircleRec(pond, 180, bounds) ||
                        CheckCollisionCircleRec(meadow, 155, bounds) ||
                        CheckCollisionCircleRec(cabin, safeRadius, bounds))
                        continue;
                    bool overlap = false;
                    for (Rectangle other : occupied)
                        if (CheckCollisionRecs(bounds, other))
                        {
                            overlap = true;
                            break;
                        }
                    if (overlap)
                        continue;
                    occupied.push_back(bounds);
                    forest.push_back(plant);
                }
    std::sort(forest.begin(), forest.end(),
              [](const Plant &a, const Plant &b) { return a.base.y < b.base.y; });
}

void DrawLetters()
{
    if (letters.empty() || progress == password)
        return;
    for (const Letter &l : letters)
    {
        if (l.taken || !Visible(l.pos, 32))
            continue;
        Vector2 pos = {l.pos.x, l.pos.y + 3 * std::sin(float(clockTime) * 2 + l.pos.x)};
        DrawCircleV(pos, 21, {255, 240, 162, 235});
        auto t = alphabet[l.value - 'A'];
        float size = 28.0f / std::max(t.width, t.height);
        DrawTextureEx(t, {pos.x - t.width * size / 2, pos.y - t.height * size / 2}, 0, size, BLACK);
    }
}

void DrawLights()
{
    float brightness = Ease((Darkness() - .42f) / .47f);
    if (brightness <= 0)
        return;
    for (auto &plant : forest)
    {
        Vector2 pos = plant.base;
        if (!plant.isTree || !Visible(pos, 90))
            continue;
        Vector2 glow = {pos.x + 48 + 9 * std::sin(clockTime + pos.y),
                        pos.y - 25 + 14 * std::cos(clockTime + pos.x)};
        DrawCircleGradient(glow, 23, Fade({169, 63, 255, 255}, .75f * brightness), {145, 42, 254, 0});
        DrawCircleV(glow, 3, Fade({233, 180, 255, 255}, brightness));
    }
}
void DrawWorld()
{
    ClearBackground({108, 168, 151, 255});
    DrawCircleGradient(cabin, safeRadius + 70, {254, 242, 162, 255}, {254, 242, 162, 0});
    DrawCircleV(cabin, safeRadius, {220, 232, 159, 255});
    DrawCircleLinesV(cabin, safeRadius, {255, 250, 193, 255});

    DrawArt(lake, {pond.x, pond.y + 82}, 164, WHITE);
    DrawLetters();
    for (auto &a : wildlife)
    {
        if (!a.alive)
            continue;
        Texture2D t = a.duck ? (Vector2Distance(a.pos, pond) < 100 ? duckSwim : duckLand)
                             : (a.moving && int(clockTime * 6) % 2 ? deer2 : deer1);
        float h = a.duck ? 43 : 68, w = h * t.width / t.height;
        DrawTexturePro(t, {0, 0, float(t.width) * (a.right ? -1 : 1), float(t.height)},
                       {a.pos.x, a.pos.y, w, h}, {w / 2, h / 2}, 0, WHITE);
    }

    // Sort all standing actors by ground position before merging them with trees.
    struct Actor
    {
        Texture2D art;
        Vector2 base;
        float height;
    };
    std::vector<Actor> actors = {{house, {cabin.x, cabin.y + 20}, 210}, {wife, wifePosition, 72}};
    actors.push_back({officeArt, office, 194});
    if (!Night())
        actors.push_back({managerArt, manager, 84});
    if (awakened)
        for (auto &e : spirits)
            if (e.alive)
                actors.push_back({enemyArt, {e.pos.x, e.pos.y + 36}, 72});
    if (state != State::Dead)
        actors.push_back({fafaFrames[currentFrame], Feet(), fafaFrames[currentFrame].height * scale});
    std::sort(actors.begin(), actors.end(), [](auto a, auto b) { return a.base.y < b.base.y; });
    size_t next = 0;
    auto drawUntil = [&](float depth) {
        while (next < actors.size() && actors[next].base.y <= depth)
        {
            auto a = actors[next++];
            if (a.art.id == house.id)
                DrawEllipse(cabin.x, cabin.y + 20, 100, 16, {89, 85, 31, 55});
            DrawArt(a.art, a.base, a.height, WHITE);
            if (a.art.id == fafaFrames[currentFrame].id && state == State::Playing &&
                (Night() || (stage != Stage::Brief && stage != Stage::Deliver)))
            {
                Vector2 grip = {a.base.x + aim.x * 17, a.base.y - 32 + aim.y * 17};
                bool left = aim.x < 0;
                DrawTexturePro(gun, {0, 0, float(gun.width) * (left ? 1 : -1), float(gun.height)},
                               {grip.x, grip.y, 27, 21}, {13, 10},
                               std::atan2(aim.y, aim.x) * RAD2DEG - (left ? 180 : 0), WHITE);
            }
            if (a.art.id == fafaFrames[currentFrame].id && DayRun() &&
                (state == State::Playing || state == State::Pause))
            {
                bool filled = bag.water;
                DrawArt(filled ? bucket : emptyBucket, {a.base.x - 20, a.base.y - 6}, 26, WHITE);
            }
        }
    };

    for (const Plant &plant : forest)
    {
        Vector2 pos = plant.base;
        if (!Visible(pos, 165))
            continue;

        drawUntil(pos.y);
        if (plant.isTree)
        {
            DrawEllipse(pos.x, pos.y, plant.height * 0.32f, 8, {25, 76, 80, 55});
            DrawArt(tree, pos, plant.height, WHITE);
            if (plant.hits)
            {
                for (int i = 0; i < 3; i++)
                    DrawCircleV({pos.x + 13 * (i - 1), pos.y - plant.height - 8}, 5,
                                i < plant.hits ? GOLD : DARKGREEN);
            }
        }
        else
            DrawArt(grass, pos, plant.height, {41, 98, 81, 175});
    }

    drawUntil(worldSize + 1);
}

// Only the feet collide, so walking behind a canopy is still possible.
bool HitsTree(Vector2 feet)
{
    for (const Plant &plant : forest)
    {
        if (!plant.isTree)
            continue;
        Vector2 trunk = {plant.base.x, plant.base.y - plant.height * 0.06f};
        if (CheckCollisionCircles(feet, 9, trunk, plant.height * 0.13f))
            return true;
    }
    return false;
}

void MovePlayer(Vector2 delta, float w, float h)
{
    // Small steps prevent skipping a trunk during a slow frame.
    int steps = std::max(1, int(std::ceil(Vector2Length(delta) / 4)));
    for (int i = 0; i < steps; ++i)
    {
        float x = Clamp(player.x + delta.x / steps, 0, worldSize - w);
        float y = Clamp(player.y + delta.y / steps, 0, worldSize - h);
        if (x != player.x && !OverWater({x + w / 2, player.y + h}) && !HitsTree({x + w / 2, player.y + h}))
            player.x = x;
        if (y != player.y && !OverWater({player.x + w / 2, y + h}) && !HitsTree({player.x + w / 2, y + h}))
            player.y = y;
    }
}

void UpdateWind(bool moving, bool safe, float dt)
{
    idleSeconds = (moving || (safe && !Night() && !DayRun())) ? 0 : idleSeconds + dt;
}

Vector2 NearbyWood(Vector2 feet)
{
    Vector2 best = cabin;
    float d = worldSize * 2;
    for (auto &p : forest)
        if (p.isTree && Vector2Distance(p.base, feet) < d)
        {
            best = p.base;
            d = Vector2Distance(best, feet);
        }
    return best;
}
Vector2 Guide(Vector2 feet)
{
    if (stage == Stage::Gather)
    {
        if (!bag.water)
            return pond;
        if (bag.huntingDone())
        {
            if (!bag.wood)
                return NearbyWood(feet);
            if (day == managerDay && !bag.visited)
                return manager;
            return cabin;
        }
        Vector2 nearest = cabin;
        float best = worldSize * 3;
        for (auto &a : wildlife)
            if (a.alive && Vector2Distance(a.pos, feet) < best)
            {
                nearest = a.pos;
                best = Vector2Distance(nearest, feet);
            }
        return nearest;
    }
    if (progress != password)
    {
        auto i = progress.find('_');
        if (i != std::string::npos)
            for (auto &l : letters)
                if (!l.taken && l.value == password[i])
                    return l.pos;
    }
    return cabin;
}
void DrawWind(Vector2 face)
{
    if (idleSeconds < hintDelay)
        return;

    Vector2 home = Vector2Normalize(Vector2Subtract(Guide(Feet()), face));
    Vector2 side = {-home.y, home.x};
    float angle = std::atan2(home.y, home.x) * RAD2DEG;
    float phase = std::fmod(idleSeconds - hintDelay, 1.8f) / 1.8f;
    // Travel across the face from the side opposite the clearing.
    Vector2 gust = Vector2Add(face, Vector2Scale(home, -96 + 276 * phase));
    float opacity = std::min(1.0f, 6 * std::min(phase, 1 - phase));
    Rectangle src = {0, 0, float(wind.width), float(wind.height)};
    // Rotate the stack with the gust, leaving the face visible between streams.
    for (float offset : {-28.0f, 28.0f})
    {
        Vector2 pos = Vector2Add(gust, Vector2Scale(side, offset));
        DrawTexturePro(wind, src, {pos.x, pos.y, 80, 30}, {40, 15}, angle, Fade(WHITE, opacity));
    }
}

// Color closed regions of the original drawing while keeping the panes transparent.
Texture2D LoadWindowArt()
{
    Image art = LoadImage("Art/in-cabin.png");
    if (!art.data)
        return {};
    ImageAlphaCrop(&art, .01f);
    ImageFormat(&art, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    Color *px = static_cast<Color *>(art.data);
    int w = art.width, h = art.height;
    std::vector<bool> visited(w * h);
    auto paint = [&](float x, float y, Color color) {
        std::vector<int> todo;
        auto add = [&](int i) {
            if (!visited[i] && px[i].a < 102)
            {
                visited[i] = true;
                todo.push_back(i);
            }
        };
        add(int(y * h) * w + int(x * w));
        for (size_t n = 0; n < todo.size(); n++)
        {
            int i = todo[n];
            if (i % w > 0)
                add(i - 1);
            if (i % w < w - 1)
                add(i + 1);
            if (i >= w)
                add(i - w);
            if (i < w * (h - 1))
                add(i + w);
            Color shade = ColorBrightness(color, .12f - .24f * float(i / w) / h);
            px[i] = ColorAlphaBlend(shade, px[i], WHITE);
        }
    };
    paint(.84f, .55f, {255, 210, 150, 255});
    for (float x : {.4f, .54f, .62f})
        paint(x, .47f, {168, 96, 55, 255});
    paint(.44f, .97f, {117, 58, 40, 255});
    paint(.04f, .12f, {123, 63, 45, 255});
    for (int i = 0; i < w * h; i++)
        if (px[i].a >= 102 && !visited[i])
            px[i] = {39, 24, 39, px[i].a};
    Texture2D result = LoadTextureFromImage(art);
    UnloadImage(art);
#ifdef __EMSCRIPTEN__
    SetTextureFilter(result, TEXTURE_FILTER_BILINEAR);
#else
    GenTextureMipmaps(&result);
    SetTextureFilter(result, TEXTURE_FILTER_TRILINEAR);
#endif
    return result;
}

bool LoadRoundArt()
{
    thinkLeft = LoadArt("Art/think-left.png", {255, 250, 223, 255}, 360);
    thinkRight = LoadArt("Art/think.png", {255, 250, 223, 255}, 360);
    bottom = LoadArt("Art/Bottom.png", {255, 234, 178, 255}, 220);
    waterMask = LoadImage("Art/Pond.png");
    if (!waterMask.data)
        return false;
    ImageAlphaCrop(&waterMask, .01f);
    ImageResize(&waterMask, int(std::round(164.f * waterMask.width / waterMask.height)), 164);
    managerArt = LoadArt("Art/manager.png", {209, 187, 132, 255}, 196);
    officeArt = LoadArt("Art/manager-cabin.png", {207, 145, 88, 255}, 388);
    keysArt = LoadArt("Art/keys.png", GOLD, 128);
    creditsArt = LoadArt("Art/credits.png", BLANK, 320, true);
    if (!IsTextureValid(managerArt) || !IsTextureValid(officeArt) || !IsTextureValid(keysArt) ||
        !IsTextureValid(creditsArt))
        return false;
    Image edges = GenImageColor(512, 512, BLANK);
    for (int y = 0; y < 512; y++)
        for (int x = 0; x < 512; x++)
        {
            float r = std::hypot(x - 256.f, y - 256.f) / 256.f;
            ImageDrawPixel(&edges, x, y, {17, 4, 39, (unsigned char)(195 * Ease((r - .43f) / .95f))});
        }
    vignette = LoadTextureFromImage(edges);
    UnloadImage(edges);
    SetTextureFilter(vignette, TEXTURE_FILTER_BILINEAR);
    windowArt = LoadWindowArt();
    if (!IsTextureValid(windowArt))
        return false;
    keyBox = LoadArt("Art/box.png", {255, 233, 179, 255}, 260);
    dayBox = LoadArt("Art/daybox.png", {255, 233, 179, 255}, 230);
    if (!IsTextureValid(keyBox) || !IsTextureValid(dayBox))
        return false;
    board = LoadArt("Art/quest-board.png", {255, 233, 179, 255}, 320);
    bubbleLeft = LoadArt("Art/chat-bubble-left.png", {255, 250, 223, 255}, 400);
    bubbleRight = LoadArt("Art/chat-bubble.png", {255, 250, 223, 255}, 400);
    wife = LoadArt("Art/fifi.png", {255, 214, 179, 255}, 144);
    lake = LoadArt("Art/Pond.png", BLANK, 328);
    gun = LoadArt("Art/gun.png", {191, 190, 175, 255}, 128);
    emptyBucket = LoadArt("Art/bucket.png", {85, 85, 85, 255}, 80);
    bucket = LoadArt("Art/bucket.png", {42, 162, 245, 255}, 80);
    duckLand = LoadArt("Art/duck-land.png", GOLD, 96);
    duckSwim = LoadArt("Art/duck-swim.png", GOLD, 96);
    deer1 = LoadArt("Art/deer-1.png", BEIGE, 144);
    deer2 = LoadArt("Art/deer-2.png", BEIGE, 144);
    pnf = LoadArt("Art/pnf.png", BLANK, 320, true);
    enemyArt = LoadArt("Art/enemy.png", {210, 169, 241, 255}, 144);
    bullet = LoadArt("Art/bullet.png", GOLD, 32);
    spiritBullet = LoadArt("Art/spirit-bullet.png", PINK, 40);
    deadArt = LoadArt("Art/dead.png", {255, 241, 199, 255}, 140);
    gameArt = LoadArt("Art/Game.png", BLANK, 140, true);
    overArt = LoadArt("Art/Over.png", BLANK, 140, true);
    for (Texture2D t :
         {enemyArt,    bullet,   spiritBullet, deadArt,    gameArt, overArt, thinkLeft, thinkRight,
          bottom,      board,    bubbleRight,  bubbleLeft, wife,    lake,    gun,       bucket,
          emptyBucket, duckLand, duckSwim,     deer1,      deer2,   pnf})
        if (!IsTextureValid(t))
            return false;
    for (int i = 0; i < 26; ++i)
    {
        alphabet[i] = LoadArt(TextFormat("Art/letters/Big Letters/%c.png", 'A' + i), BLANK, 80, true);
        lower[i] = LoadArt(TextFormat("Art/letters/small letters/%c.png", 'a' + i), BLANK, 80, true);
        if (!IsTextureValid(lower[i]) || !IsTextureValid(alphabet[i]))
            return false;
    }
    return true;
}

// Sample separated spots, reserving enough room for the whole floating glyph.
std::vector<Vector2> FindSpots()
{
    std::vector<Vector2> spots;
    for (int y = 48; y < worldSize - 32; y += 80)
        for (int x = 48; x < worldSize - 32; x += 80)
        {
            Vector2 pos = {float(x + GetRandomValue(-10, 10)), float(y + GetRandomValue(-10, 10))};
            if (Vector2Distance(pos, office) < 220 || Vector2Distance(pos, pond) < 160 ||
                Vector2Distance(pos, cabin) < safeRadius + 45 || HitsTree(pos))
                continue;
            Rectangle box = {pos.x - 26, pos.y - 26, 52, 52};
            bool clear = true;
            for (const auto &plant : forest)
                if (CheckCollisionRecs(box, PlantBounds(plant)))
                {
                    clear = false;
                    break;
                }
            if (clear)
                spots.push_back(pos);
        }
    return spots;
}

void Scatter()
{
    // Each row is a night's word pool, starting with three letters on day one.
    static constexpr const char *words[totalDays][12] = {
        {"OAK", "FOX", "OWL", "ELM", "ASH", "BEE", "LOG", "SUN", "FOG", "DEN", "BAT", "SKY"},
        {"PINE", "MOON", "DEER", "DUCK", "FIRE", "LAKE", "MOSS", "WOLF", "BARK", "FROG", "LEAF", "NEST"},
        {"CABIN", "RIVER", "NIGHT", "ACORN", "TRAIL", "MAPLE", "RAVEN", "GRASS", "CEDAR", "FLAME", "STONE",
         "CREEK"}};
    const auto &choices = words[day - 1];
    password = choices[GetRandomValue(0, int(std::size(choices)) - 1)];
    progress.assign(password.size(), '_');
    std::string pool = password;
    while (pool.size() < letterCount)
    {
        char c = 'A' + GetRandomValue(0, 25);
        if (password.find(c) == std::string::npos)
            pool += c;
    }
    auto spots = FindSpots();
    // In an unusually dense forest, clear small patches instead of losing letters.
    if (spots.size() < letterCount)
    {
        spots.clear();
        for (int i = 0; i < letterCount; ++i)
        {
            Vector2 pos = {float(200 + 400 * (i % 10)), float(400 + 800 * (i / 10))};
            if (Vector2Distance(pos, office) < 220 || Vector2Distance(pos, pond) < 160 ||
                Vector2Distance(pos, cabin) < safeRadius + 45)
                pos.y += 350;
            Rectangle box = {pos.x - 40, pos.y - 40, 80, 80};
            forest.erase(
                std::remove_if(forest.begin(), forest.end(),
                               [&](const Plant &p) { return CheckCollisionRecs(box, PlantBounds(p)); }),
                forest.end());
            spots.push_back(pos);
        }
    }
    letters.clear();
    // Keep the required route within a minute of walking, even for repeated letters.
    float angle = GetRandomValue(0, 359) * DEG2RAD;
    for (char c : pool)
    {
        int index = GetRandomValue(0, int(spots.size()) - 1);
        float radius = GetRandomValue(380, 750);
        if (letters.size() < password.size())
        {
            Vector2 target = {cabin.x + radius * std::cos(angle), cabin.y + radius * std::sin(angle)};
            angle += 2 * PI / password.size();
            for (size_t j = 0; j < spots.size(); j++)
                if (Vector2Distance(target, spots[j]) < Vector2Distance(target, spots[index]))
                    index = int(j);
        }
        else
        {
            for (int tries = 0; tries < 30 && Vector2Distance(spots[index], cabin) > 1100; tries++)
                index = GetRandomValue(0, int(spots.size()) - 1);
        }
        letters.push_back({c, spots[index]});
        spots[index] = spots.back();
        spots.pop_back();
    }
    for (int i = letterCount - 1; i > 0; --i)
        std::swap(letters[i], letters[GetRandomValue(0, i)]);
}

void ResetQuest()
{
    bag = {};
    morningLeft = morningLimit;
    thoughtTime = 0;
    pickup.age = flightTime;
    remaining = nightLength;
    expired = false;
    penalty = 0;
    wildlife.clear();
    wifePosition = fifi;
    stage = Stage::Brief;
    Place({2040, 2100});
    state = State::Playing;
    shots.clear();
    letters.clear();
    progress.clear();
    awakened = false;
    spirits = {};
    currentFrame = 0;
    aim = {1, 0};
    mouseAim = false;
    idleSeconds = reload = animTimer = rejection = sceneTime = 0;
    camera.target = cabin;
}

void StartStory()
{
    selection = 0;
    clockTime = 0;
    ResetQuest();
    CreateForest();
    day = 1;
    todayKey = gateKey = password = "forestcabin";
    progress = password;
    lineIndex = 0;
    lineTime = 0;
    Place({1980, 2350});
    wifePosition = {2060, 2350};
    state = State::Intro;
}

Letter *NearbyLetter(Vector2 feet)
{
    for (auto &l : letters)
        if (!l.taken && Vector2Distance(feet, l.pos) <= 46)
            return &l;
    return nullptr;
}

void Collect(Letter &letter)
{
    if (!Night() || letter.taken || password == progress)
        return;
    letter.taken = true;
    for (size_t i = 0; i < password.size(); ++i)
        if (password[i] == letter.value && progress[i] == '_')
        {
            progress[i] = letter.value;
            Audio::play(Audio::PickupBell, 1.05f + .05f*i);
            return;
        }
    remaining = std::max(0.f, remaining - wrongCost);
    Audio::play(Audio::Reject, 1.25f);
    penalty = 1.5f;
    if (remaining <= 0)
    {
        expired = true;
        gateKey = password;
        state = State::Dead;
    }
}

// Replace defeated spirits outside the viewport, including during cabin defense.
bool SpiritCanStand(Vector2 pos)
{
    // Include the whole sprite, even when it approaches from the side.
    return pos.x >= 26 && pos.x <= worldSize - 26 && pos.y >= 36 && pos.y <= worldSize - 36 &&
           Vector2Distance(pos, cabin) > safeRadius + 45 && !OverWater({pos.x, pos.y + 36}, 14) &&
           !HitsTree({pos.x, pos.y + 36});
}
void Spawn(Spirit &e, Vector2 center)
{
    float start = GetRandomValue(0, 359) * DEG2RAD;
    for (int i = 0; i < 72; i++)
    {
        float a = start + i * 2.4f;
        Vector2 pos = {center.x + 535 * std::cos(a), center.y + 535 * std::sin(a)};
        if (!SpiritCanStand(pos))
            continue;
        if (i < 24 && Visible(pos, 40))
            continue;
        bool close = false;
        for (auto &other : spirits)
            if (&other != &e && Vector2Distance(pos, other.pos) < 210)
                close = true;
        if (!close)
        {
            e = {pos, 3, true};
            return;
        }
    }
    for (float y = 70; y < worldSize; y += 110)
        for (float x = 70; x < worldSize; x += 110)
            if (SpiritCanStand({x, y}) && Vector2Distance({x, y}, center) > 540 &&
                Vector2Distance({x, y}, center) < 900)
            {
                e = {{x, y}, 4, true};
                return;
            }
    e.alive = false;
}
// Roles are tied to slots so a replacement inherits the defeated spirit's job.
enum class Role
{
    Chase,
    Lead,
    Trail,
    Guard,
    Roam,
    Intercept
};
constexpr Role roles[] = {Role::Chase, Role::Lead, Role::Trail, Role::Guard, Role::Roam, Role::Intercept, Role::Trail};
static_assert(std::size(roles) == maxSpirits);
Vector2 heading = {1, 0};
float nightClock = 0, volleyDelay = 0;
constexpr float twoSteps = 150;
struct Tactic
{
    Vector2 target;
    float speed;
    float stop;
};

Tactic ChooseTactic(Role role, Vector2 pos, Vector2 center)
{
    Vector2 ahead = Vector2Add(center, Vector2Scale(heading, twoSteps));
    Vector2 behind = Vector2Subtract(center, Vector2Scale(heading, twoSteps));
    Vector2 side = {-heading.y, heading.x};
    switch (role)
    {
    case Role::Chase:
        return {center, 68, 185};
    case Role::Lead:
        return {ahead, 59, 65};
    case Role::Trail:
        return {behind, 54, 75};
    case Role::Guard: {
        Vector2 guard = cabin;
        float nearest = worldSize * 2;
        for (const auto &l : letters)
        {
            if (l.taken || password.find(l.value) == std::string::npos)
                continue;
            float d = Vector2Distance(pos, l.pos);
            if (d < nearest)
            {
                nearest = d;
                guard = l.pos;
            }
        }
        return {guard, 46, 120};
    }
    case Role::Roam: {
        if (Vector2Distance(pos, center) < 260)
            return {Vector2Add(center, Vector2Scale(side, 185)), 48, 60};
        float angle = nightClock * .18f;
        return {Vector2Add(cabin, {620 * std::cos(angle), 620 * std::sin(angle)}), 38, 40};
    }
    case Role::Intercept:
        if (std::fmod(nightClock, 10.f) < 3.5f)
            return {Vector2Add(ahead, Vector2Scale(heading, 85)), 65, 50};
        return {Vector2Subtract(center, Vector2Scale(side, 390)), 40, 95};
    }
    return {pos, 0, 0};
}

void UpdateSpirits(Vector2 center, float dt)
{
    if (!Night())
        return;
    nightClock += dt;
    volleyDelay = std::max(0.f, volleyDelay - dt);
    for (size_t i = 0; i < spirits.size(); ++i)
    {
        auto &e = spirits[i];
        if (!awakened || !e.alive || Vector2Distance(e.pos, center) > 980)
        {
            Spawn(e, center);
            e.reload += i * .55f;
        }
        if (!e.alive)
            continue;
        auto plan = ChooseTactic(roles[i], e.pos, center);
        Vector2 delta = Vector2Subtract(plan.target, e.pos);
        float distance = Vector2Length(delta);
        Vector2 dir = Vector2Normalize(delta);
        // Separate overlapping spirits and leave room for FAFA to dodge.
        if (Vector2Distance(e.pos, center) < 110)
        {
            dir = Vector2Normalize(Vector2Subtract(e.pos, center));
        }
        else if (distance <= plan.stop)
            dir = {};
        for (const auto &other : spirits)
        {
            if (&other == &e || !other.alive)
                continue;
            Vector2 gap = Vector2Subtract(e.pos, other.pos);
            float d = Vector2Length(gap);
            if (d < 95)
                dir = Vector2Add(dir, Vector2Scale(Vector2Normalize(gap), 1.4f * (1 - d / 95)));
        }
        float step = plan.speed * dt;
        // Try both sides of a trunk without taking an extra step in the same frame.
        if (std::fmod(nightClock + 1.3f * i, 7.f) < 6.f)
        {
            for (float angle : {0.f, .7f, -.7f, 1.45f, -1.45f})
            {
                Vector2 move = Vector2Rotate(Vector2Normalize(dir), angle);
                Vector2 next = Vector2Add(e.pos, Vector2Scale(move, step));
                if (SpiritCanStand(next))
                {
                    e.pos = next;
                    break;
                }
            }
        }
        e.reload -= dt;
        if (volleyDelay > 0 || e.reload > 0 || Vector2Distance(Feet(), cabin) <= safeRadius ||
            Vector2Distance(e.pos, center) > shotRange || !Visible(e.pos, 0))
            continue;
        Vector2 toward = Vector2Normalize(Vector2Subtract(center, e.pos));
        shots.push_back({e.pos, Vector2Scale(toward, spiritBulletSpeed), true});
        e.reload = spiritReload;
        volleyDelay = volleyInterval;
    }
    awakened = true;
}

// Harvest only the trunk that received the third hit.
bool HitWood(Vector2 point)
{
    if (bag.wood || stage != Stage::Gather)
        return false;
    for (auto it = forest.begin(); it != forest.end(); ++it)
    {
        if (!it->isTree)
            continue;
        Rectangle trunk = {it->base.x - it->height * .15f, it->base.y - it->height * .64f, it->height * .30f,
                           it->height * .64f};
        if (!CheckCollisionCircleRec(point, 6, trunk))
            continue;
        if (++it->hits == 3)
        {
            bag.wood = true;
            Gather({it->base.x, it->base.y - it->height * .5f});
            forest.erase(it);
        }
        return true;
    }
    return false;
}

// Check the entire step so even grazing shots stop at the magical barrier.
bool BlockedShot(Vector2 from, Vector2 to)
{
    Vector2 step = Vector2Subtract(to, from);
    float lengthSq = Vector2LengthSqr(step);
    float t =
        lengthSq > 0 ? Clamp(Vector2DotProduct(Vector2Subtract(cabin, from), step) / lengthSq, 0, 1) : 0;
    return Vector2Distance(Vector2Lerp(from, to, t), cabin) <= safeRadius + 8;
}
void UpdateShots(Vector2 center, float dt)
{
    for (auto &shot : shots)
    {
        if (shot.hostile && !Night())
        {
            shot.distanceLeft = 0;
            continue;
        }
        float travel = std::min(shot.distanceLeft, Vector2Length(shot.velocity) * dt);
        Vector2 next = Vector2Add(shot.pos, Vector2Scale(Vector2Normalize(shot.velocity), travel));
        if (BlockedShot(shot.pos, next))
        {
            shot.distanceLeft = 0;
            continue;
        }
        shot.pos = next;
        shot.distanceLeft -= travel;
        if (shot.hostile)
        {
            if (Vector2Distance(Feet(), cabin) > safeRadius &&
                CheckCollisionCircleRec(shot.pos, 8, {center.x - 11, center.y - 30, 22, 60}))
            {
                state = State::Dead;
                shot.distanceLeft = 0;
                break;
            }
        }
        else if (HitWood(shot.pos))
            shot.distanceLeft = 0;
        else if (Hunt(shot.pos))
            shot.distanceLeft = 0;
        else if (awakened)
        {
            for (auto &e : spirits)
                if (e.alive && CheckCollisionCircleRec(shot.pos, 6, {e.pos.x - 22, e.pos.y - 34, 44, 68}))
                {
                    Spawn(e, center);
                    shot.distanceLeft = 0;
                    break;
                }
        }
    }
    shots.erase(
        std::remove_if(shots.begin(), shots.end(), [](const Shot &shot) { return shot.distanceLeft <= 0; }),
        shots.end());
}

void DrawRound(Vector2 center, Vector2 feet)
{
    for (const Shot &shot : shots)
    {
        Texture2D t = shot.hostile ? spiritBullet : bullet;
        float angle = std::atan2(shot.velocity.y, shot.velocity.x) * RAD2DEG;
        DrawCircleGradient(shot.pos, 21, shot.hostile ? PINK : GOLD, BLANK);
        DrawTexturePro(t, {0, 0, float(t.width), float(t.height)}, {shot.pos.x, shot.pos.y, 26, 17},
                       {13, 8.5f}, angle, WHITE);
    }
    if (state == State::Dead)
        DrawArt(deadArt, feet, 70, WHITE);
    else if (state == State::Playing)
    {
        if (!Night() && (stage == Stage::Brief || stage == Stage::Deliver))
            return;
        DrawWind({center.x, player.y + 14});
        Vector2 target = Vector2Add(center, Vector2Scale(aim, 48));
        DrawCircleV(target, 5, BLACK);
        DrawCircleV(target, 3, RAYWHITE);
    }
}

constexpr Color goldInk = {255, 236, 153, 255}, panel = {17, 40, 46, 237}, coral = {255, 146, 115, 255};
// The two alphabet directories act as a proportional bitmap font.
float Lettering(const char *msg, float x, float y, float h, Color color, bool draw)
{
    float start = x;
    for (const char *p = msg; *p; ++p)
    {
        char c = *p;
        bool small = c >= 'a' && c <= 'z';
        if (small || (c >= 'A' && c <= 'Z'))
        {
            Texture2D t = small ? lower[c - 'a'] : alphabet[c - 'A'];
            bool tall = !small || std::string("bdfhijklt").find(c) != std::string::npos;
            bool low = small && std::string("gjpqy").find(c) != std::string::npos;
            float height = h * (tall ? 1.f : low ? .94f : .76f);
            float w = Clamp(height * t.width / t.height, .22f * h, .89f * h);
            if (draw)
                DrawTexturePro(t, {0, 0, float(t.width), float(t.height)},
                               {x, y + (tall ? 0 : .24f * h), w, height}, {}, 0, color);
            x += w + .09f * h;
        }
        else
        {
            if (draw)
            {
                if (c == '?')
                {
                    DrawRing({x + h * .25f, y + h * .24f}, h * .15f, h * .23f, 180, 420, 24, color);
                    DrawLineEx({x + h * .35f, y + h * .4f}, {x + h * .2f, y + h * .55f}, h * .08f, color);
                    DrawLineEx({x + h * .2f, y + h * .53f}, {x + h * .2f, y + h * .73f}, h * .08f, color);
                    DrawCircleV({x + h * .2f, y + h * .94f}, h * .07f, color);
                    x += .32f * h;
                }
                if (c == '.' || c == '!')
                    DrawCircleV({x + h * .12f, y + h * .94f}, h * .07f, color);
                if (c == '!')
                    DrawLineEx({x + h * .15f, y}, {x + h * .12f, y + h * .72f}, h * .08f, color);
                if (c == ',' || c == 39)
                    DrawLineEx({x + .13f * h, y + h * (c == 44 ? .88f : 0.f)},
                               {x + .04f * h, y + h * (c == 44 ? 1.1f : .23f)}, 2, color);
                if (c == '/')
                    DrawLineEx({x + .04f*h, y + h}, {x + .4f*h, y}, .08f*h, color);
                if (c == '_')
                    DrawLineEx({x, y + h}, {x + h * .54f, y + h}, 2, color);
            }
            x += h * (c == ' ' ? .38f : c == '_' ? .66f : c == '/' ? .46f : .24f);
        }
    }
    return x - start;
}

void TextAt(const char *msg, float cx, float cy, float size, float maxWidth, Color color)
{
    float width = Lettering(msg, 0, 0, size, color, false);
    if (width > maxWidth)
    {
        size *= maxWidth / width;
        width = maxWidth;
    }
    Lettering(msg, cx - width / 2, cy - size * .53f, size, color, true);
}
void Caption(const char *msg, int y, int size = 20, Color color = RAYWHITE)
{
    TextAt(msg, 400, y + size * .5f, size, 740, color);
}
void Hint(const char *msg)
{
    float width = Clamp(Lettering(msg, 0, 0, 20, WHITE, false) + 108, 350, 752);
    float y = 300 + uiHalfH - 47;
    DrawTexturePro(bottom, {0, 0, float(bottom.width), float(bottom.height)},
                   {400 - width / 2, y - 45, width, 90}, {}, 0, WHITE);
    TextAt(msg, 400, y, 19, width * .79f, BLACK);
}

// Locate the speech tail in HUD coordinates after world zoom and window scaling.
void Talk(Vector2 speaker, const char *first, const char *second)
{
    bool thinking = Vector2Distance(speaker, wifePosition) < .1f;
    Vector2 head = {speaker.x, speaker.y - 70};
    Vector2 screen = GetScreenToWorld2D(GetWorldToScreen2D(head, camera), ui);
    bool left = screen.x > 400;
    Texture2D bubble = thinking ? (left ? thinkLeft : thinkRight) : (left ? bubbleLeft : bubbleRight);
    float w = thinking ? 246 : 265, h = thinking ? 156 : 160;
    float x = Clamp(screen.x + (left ? -w + 6 : thinking ? -32 : 3), 408 - uiHalfW, 392 + uiHalfW - w);
    float y = Clamp(screen.y - h + (thinking ? 0 : 23), 308 - uiHalfH, 300 + uiHalfH - h - 78);
    DrawTexturePro(bubble, {0, 0, float(bubble.width), float(bubble.height)}, {x, y, w, h}, {}, 0, WHITE);
    float cx = x + w * (thinking ? .5f : left ? .46f : .53f);
    TextAt(first, cx, y + h * (*second ? .39f : .47f), 20, w * .60f, BLACK);
    TextAt(second, cx, y + h * .55f, 20, w * .60f, BLACK);
}

// The supplied alphabet has no digits. Use short pen strokes for the countdown.
void TimerDigit(int value, float x, Color color)
{
    const char *paths[] = {"01340",  "13",      "012543", "013 25 34", "05213",
                           "105234", "1054325", "013",    "0134052",   "325013"};
    Vector2 pts[] = {{0, 0}, {12, 0}, {12, 11}, {12, 22}, {0, 22}, {0, 11}};
    const char *path = paths[value];
    for (int i = 1; path[i]; i++)
    {
        if (path[i] == ' ' || path[i - 1] == ' ')
            continue;
        auto a = pts[path[i - 1] - '0'], b = pts[path[i] - '0'];
        DrawLineEx({x + a.x, 62 + a.y}, {x + b.x, 62 + b.y}, 2.8f, color);
    }
}

void QuestBoard()
{
    DrawTexturePro(board, {0, 0, float(board.width), float(board.height)}, {10, 8, 236, 146}, {}, 0, WHITE);
    const char *numbers[] = {"One", "Two", "Three"};
    TextAt(Night() ? "Night" : "Day", 171, 47, 16, 57, BLACK);
    if (Night())
        TextAt("Tomorrow's key", 124, 105, 19, 181, BLACK);
    else
    {
        TextAt(bag.water ? "Water   OK" : "Water", 73, 94, 15, 81, bag.water ? DARKGREEN : BLACK);
        TextAt(bag.wood ? "Wood   OK" : "Wood", 170, 94, 15, 80, bag.wood ? DARKGREEN : BLACK);
        if (day == managerDay)
            TextAt(bag.visited ? "Manager   OK" : "Visit manager", 124, 117, 15, 172,
                   bag.visited ? DARKGREEN : BLACK);
        else for (int i = 0; i < 2; i++)
        {
            float x = 63 + i * 92;
            TextAt(i ? "Deer" : "Duck", x, 117, 14, 40, BLACK);
            for (int n = 0; n < huntGoal; n++)
            {
                DrawCircle(x + 26 + n * 11, 117, 5, DARKBROWN);
                DrawCircle(x + 26 + n * 11, 117, 3, n < (i ? bag.deer : bag.ducks) ? GOLD : WHITE);
            }
        }
    }
    DrawTexturePro(dayBox, {0, 0, float(dayBox.width), float(dayBox.height)}, {292, 5, 216, 104}, {}, 0,
                   WHITE);
    TextAt(TextFormat("%s %s",
                      Night()             ? "Night"
                      : morningLeft <= 10 ? "Dusk"
                                          : "Day",
                      numbers[day - 1]),
           400, 44, 20, 155, BLACK);
    int seconds = int(std::ceil(Night() ? remaining : morningLeft));
    Color tone = penalty > 0 || seconds <= 15 ? MAROON : BLACK;
    if (seconds >= 100)
        TimerDigit(seconds / 100, 341, tone);
    TimerDigit(seconds / 10 % 10, 360, tone);
    TimerDigit(seconds % 10, 379, tone);
    TextAt("sec", 421, 74, 18, 46, tone);
}
void Veil(float alpha)
{
    DrawRectangleRec({400 - uiHalfW, 300 - uiHalfH, 2 * uiHalfW, 2 * uiHalfH}, Fade({8, 18, 39, 255}, alpha));
}

void DrawInterior()
{
    // Wood surrounds the animated view through the window.
    DrawRectangleRec({400 - uiHalfW, 300 - uiHalfH, uiHalfW * 2, uiHalfH * 2}, {87, 45, 42, 255});
    for (float y = 300 - uiHalfH; y < 300 + uiHalfH; y += 48)
    {
        DrawLineEx({400 - uiHalfW, y}, {400 + uiHalfW, y}, 3, {55, 28, 31, 255});
        DrawLineEx({400 - uiHalfW, y + 4}, {400 + uiHalfW, y + 4}, 1, {169, 93, 49, 255});
    }
    DrawCircleGradient({105, 490}, 420, {255, 164, 72, 120}, {248, 155, 76, 0});
    DrawRectangleGradientV(66, 148, 710, 346, {25, 26, 66, 255}, {123, 103, 175, 255});
    for (int i = 0; i < 48; i++)
        DrawCircle(85 + i * 97 % 650, 167 + i * 71 % 125, 1, WHITE);
    DrawCircleGradient({548, 213}, 74, {235, 228, 255, 145}, {198, 175, 249, 0});
    DrawCircle(548, 213, 24, {255, 238, 198, 255});
    DrawRectangle(64, 338, 704, 154, {51, 73, 86, 255});
    for (int i = 0; i < 10; i++)
        DrawArt(tree, {100.f + i * 68, 371.f + (i % 3) * 16}, 80 + (i % 4) * 22, {76, 85, 128, 255});
    // Only the arc above the sill is visible through the lower panes.
    for (int x = 245; x < 565; x++)
    {
        int y = int(705 - std::sqrt(float(262 * 262 - (x - 405) * (x - 405))));
        DrawRectangle(x, y, 1, 496 - y, {126, 139, 103, 255});
        DrawRectangle(x, y, 1, 2, goldInk);
    }
    DrawArt(enemyArt, {335 + 32 * std::sin(clockTime * .65f), 415 + 4 * std::sin(clockTime * 3)}, 61, WHITE);
    for (int i = 0; i < 14; i++)
    {
        Vector2 p = {130.f + i * 42 + 9 * std::sin(clockTime + i),
                     356.f + float(i * 31 % 78) + 8 * std::cos(clockTime + i)};
        DrawCircleGradient(p, 16, {185, 75, 255, 180}, {151, 56, 255, 0});
        DrawCircleV(p, 2, {246, 184, 255, 255});
    }
    DrawRectangle(407, 148, 40, 365, {144, 78, 42, 255});
    DrawRectangle(402, 148, 4, 365, {227, 153, 91, 255});
    DrawRectangle(751, 140, 49, 391, {123, 63, 45, 255});
    DrawTexturePro(windowArt, {0, 0, float(windowArt.width), float(windowArt.height)}, {0, 140, 800, 394}, {},
                   0, WHITE);
    DrawRectangle(0, 130, 800, 22, {114, 58, 34, 255});
    DrawRectangle(0, 148, 800, 4, {216, 135, 71, 255});
    DrawRectangle(0, 526, 800, 14, {60, 27, 30, 255});
    DrawRectangle(0, 526, 800, 3, {226, 149, 82, 255});
    DrawRectangleRec({400 - uiHalfW, 300 - uiHalfH, uiHalfW * 2, uiHalfH * 2},
                     Fade({255, 192, 108, 255}, .6f * (1 - Darkness())));
}

void DrawScene()
{
    if (InCabin())
        DrawInterior();
    if (state == State::Intro && lineIndex == indoors)
        Veil(1 - Ease(std::abs(lineTime - 1.6f) / .5f));
    if (state == State::Intro && lineIndex == sunrise)
        Veil(1 - Ease(std::abs(lineTime - 1.35f) / 1.35f));
    if (lineTime >= Transition())
    {
        const Line &l = state == State::Intro         ? opening[lineIndex]
                        : state == State::MorningChat ? mornings[day - 1][lineIndex]
                        : state == State::ManagerChat ? meeting[lineIndex]
                        : state == State::Ending      ? ending[lineIndex]
                                                      : evenings[day - 1][lineIndex];
        int speech = int(state)*100 + lineIndex;
        if (Audio::spoken != speech)
        {
            Audio::spoken = speech;
            if (std::string(l.a) != "...")
                Audio::play(l.fifi == 1 ? Audio::Fifi : Audio::Fafa,
                            (l.fifi == 2 ? .76f : .96f) + .04f * (lineIndex % 4));
        }
        Vector2 head = l.fifi == 2 ? manager : l.fifi == 1 ? wifePosition : Feet();
        head.y -= 70;
        Vector2 anchor = GetScreenToWorld2D(GetWorldToScreen2D(head, camera), ui);
        if (InCabin())
            anchor = l.fifi ? Vector2{145, 258} : Vector2{660, 238};
        bool left = anchor.x > 400;
        auto art = l.fifi == 1 ? (left ? thinkLeft : thinkRight) : (left ? bubbleLeft : bubbleRight);
        float w = 338, h = 212;
        float x = Clamp(anchor.x + (left          ? -w + 12
                                    : l.fifi == 1 ? -43
                                                  : 6),
                        410 - uiHalfW, 390 + uiHalfW - w);
        float y = Clamp(anchor.y - h + (l.fifi == 1 ? 2 : 24), 8, 298);
        if (state == State::ManagerChat) y = std::max(8.f, y - 38.f);
        DrawTexturePro(art, {0, 0, float(art.width), float(art.height)}, {x, y, w, h}, {}, 0, WHITE);
        float cx = x + w * (l.fifi == 1 ? .50f : left ? .46f : .53f);
        float cy = y + h * (l.fifi == 1 ? .435f : .47f);
        if (*l.c)
        {
            TextAt(l.a, cx, cy - 27, 22, 192, BLACK);
            TextAt(l.b, cx, cy, 22, 207, BLACK);
            TextAt(l.c, cx, cy + 25, 22, l.fifi == 1 ? 165 : 182, BLACK);
        }
        else if (!*l.b)
            TextAt(l.a, cx, cy, 22, 200, BLACK);
        else
        {
            TextAt(l.a, cx, cy - 14, 22, 203, BLACK);
            TextAt(l.b, cx, cy + 14, 22, 194, BLACK);
        }
        Hint("Enter   Continue       Space   Skip");
    }
    else
        TextAt("Space   Skip", 400, 565, 18, 156, WHITE);
}

void DrawHUD(Vector2 feet)
{
    if (Cinematic())
    {
        DrawScene();
        return;
    }
    if (state == State::Dead)
    {
        Veil(.48f);
        DrawArt(gameArt, {286, 342}, 80, goldInk);
        DrawArt(overArt, {519, 339}, 74, goldInk);
        if (expired)
            Caption(Night() ? "Time ran out. The gate is locked."
                            : "Night fell before you got home with supplies.",
                    387, 22, goldInk);
        Hint("R  Restart story      Esc  Main menu");
        return;
    }
    if (state == State::Won)
    {
        Veil(std::min(1.f, sceneTime * .6f));
        if (sceneTime > 1.6f)
        {
            DrawArt(creditsArt, {400, 376}, 196, goldInk);
            Caption("Three days survived", 415, 25, WHITE);
            Hint("Enter  Main menu");
        }
        return;
    }
    QuestBoard();
    DrawTexturePro(keyBox, {0, 0, float(keyBox.width), float(keyBox.height)}, {545, 8, 244, 117}, {}, 0,
                   WHITE);
    TextAt(Night() ? "Tomorrow's key" : "Today's key", 664, 46, 19, 194, BLACK);
    if (!Night())
        TextAt(todayKey.c_str(), 664, 79, 20, 192, BLACK);
    else
        for (size_t i = 0; i < password.size(); i++)
        {
            char glyph[] = {password[i], 0};
            float spacing = std::min(32.f, 192.f / password.size());
            float x = 664 + (float(i) - (password.size() - 1) * .5f) * spacing;
            TextAt(glyph, x, 78, 21, 29, progress[i] == '_' ? BLACK : DARKGREEN);
            if (progress[i] != '_')
                DrawLineEx({x - 10, 94}, {x + 10, 94}, 2, DARKGREEN);
        }
    if (rejection > 0 && !(Night() && progress == password))
    {
        Veil(.48f);
        DrawArt(pnf, {400, 376}, 152, coral);
        return;
    }
    bool near = Vector2Distance(feet, fifi) < 95;
    switch (stage)
    {
    case Stage::Brief:
        if (near)
            Talk(fifi, greetings[day - 1][0], greetings[day - 1][1]);
        Hint(near ? "E   Talk to Fifi" : "Reach Fifi to begin the day.");
        break;
    case Stage::Gather:
        if (day == managerDay && !bag.visited && Vector2Distance(feet, manager) < 100)
            Hint("E   Talk to the forest manager");
        else if (!bag.water && AtShore(feet))
            Hint("E   Fill the bucket");
        else if (!bag.water)
            Hint("Water to the east. Stand still for one second.");
        else if (bag.ducks < huntTarget())
            Hint("Hunt three ducks near the pond.");
        else if (bag.deer < huntTarget())
            Hint("Look west for deer. Stand still for directions.");
        else if (!bag.wood)
            Hint("Hit the same trunk three times.");
        else if (day == managerDay && !bag.visited)
            Hint("Find the manager at the far southwest edge.");
        else
            Hint("Head back to Fifi.");
        break;
    case Stage::Return:
        Hint("Get back inside the clearing before dark!");
        break;
    case Stage::Deliver:
        Hint(near ? "E   Give Fifi the supplies and start dusk" : "Safe! Bring the supplies to Fifi.");
        break;
    case Stage::Dusk:
    case Stage::Leave:
        break;
    case Stage::Letters:
        if (penalty > 0)
        {
            Talk(Feet(), "That letter cost", "me time!");
            Hint("Fifteen seconds lost.");
        }
        else if (progress == password)
        {
            if (near)
                Talk(Feet(), keysFound[day - 1][0], keysFound[day - 1][1]);
            Hint(near ? (day == totalDays ? "E   Leave with Fifi" : "E   Give Fifi the password")
                      : "Return to Fifi with the password.");
        }
        else if (auto *l = NearbyLetter(feet))
            Hint(TextFormat("E   Pick up %c", l->value));
        else
            Hint("Stop for one second to get a hint from the wind.");
        break;
    }
}

void MenuInput()
{
    if (state == State::Help)
    {
        if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER))
            state = previousMenu;
        return;
    }
    bool pause = state == State::Pause;
    int count = pause ? 4 : 3;
#ifdef __EMSCRIPTEN__
    if (!pause)
        count = 2;
#endif
    if (IsKeyPressed(KEY_DOWN))
        selection = (selection + 1) % count;
    if (IsKeyPressed(KEY_UP))
        selection = (selection + count - 1) % count;
    if (pause && IsKeyPressed(KEY_ESCAPE))
    {
        state = State::Playing;
        return;
    }
    if (!IsKeyPressed(KEY_ENTER))
        return;
    if (selection == 1)
    {
        previousMenu = state;
        state = State::Help;
        return;
    }
    if (pause)
    {
        if (selection == 0)
            state = State::Playing;
        if (selection == 2)
            StartStory();
        if (selection == 3)
        {
            selection = 0;
            ResetQuest();
            state = State::Menu;
        }
    }
    else if (selection == 0)
    {
        StartStory();
    }
    else
        quitGame = true;
    selection = 0;
}

void DrawMenu()
{
    Veil(.48f);
    if (state == State::Help)
    {
        DrawRectangleRounded({36, 75, 728, 450}, .12f, 16, panel);
        constexpr const char *bindings[][2] = {
            {"WASD", "Movement"},
            {"Mouse / Arrow keys", "Aim"},
            {"Left click", "Shoot"},
            {"Spacebar", "Shoot / Skip cutscene"},
            {"E", "Pickup"},
            {"R", "Restart"},
            {"Esc", "Pause"}
        };
        float y = 123;
        for (const auto &binding : bindings)
        {
            TextAt(binding[0], 218, y, 25, 296, goldInk);
            DrawLineEx({378, y}, {424, y}, 3, goldInk);
            DrawLineEx({412, y - 9}, {425, y}, 3, goldInk);
            DrawLineEx({412, y + 9}, {425, y}, 3, goldInk);
            TextAt(binding[1], 586, y, 25, 296, RAYWHITE);
            y += 59;
        }
        return;
    }
    bool pause = state == State::Pause;
    if (pause)
        Caption("Paused", 120, 48, goldInk);
    else
    {
        DrawArt(pnf, {400, 220}, 180, {49, 25, 15, 255});
        DrawArt(pnf, {400, 217}, 180, {226, 166, 103, 255});
    }
    const char *options[] = {pause ? "Resume" : "Play", "Tutorial", pause ? "Restart story" : "Quit",
                             "Main menu"};
    int limit = pause ? 4 : 3;
#ifdef __EMSCRIPTEN__
    if (!pause)
        limit = 2;
#endif
    for (int i = 0; i < limit; ++i)
    {
        float y = (pause ? 218.f : 285.f) + 78 * i;
        bool focus = i == selection;
        float w = focus ? 284.f : 252.f, h = focus ? 78.f : 70.f;
        DrawTexturePro(dayBox, {0, 0, float(dayBox.width), float(dayBox.height)},
                       {400 - w/2, y - h/2, w, h}, {}, 0, focus ? WHITE : Color{186, 184, 179, 255});
        TextAt(options[i], 400, y - 2, focus ? 26 : 23, w * .77f, {48, 30, 20, 255});
        if (focus)
            for (float side : {-1.f, 1.f})
            {
                Vector2 tip = {400 + side * 151, y};
                DrawLineEx({tip.x + side * 12, y - 10}, tip, 4, goldInk);
                DrawLineEx({tip.x + side * 12, y + 10}, tip, 4, goldInk);
            }
    }
    Caption("Arrows     Select      Enter     Confirm", 532, 20);
}

void Morning()
{
    ResetQuest();
    selection = 0;
    gateKey = password;
    progress = todayKey;
    Populate();
}

void StartNight()
{
    stage = Stage::Letters;
    wildlife.clear();
    shots.clear();
    spirits.assign(firstNightSpirits + day - 1, Spirit{});
    heading = {1, 0};
    nightClock = volleyDelay = 0;
    awakened = false;
    remaining = nightLength;
    penalty = idleSeconds = reload = 0;
    Scatter();
}

void QuestStep(Vector2 oldFeet, bool interact)
{
    Vector2 feet = Feet();
    bool inside = Vector2Distance(feet, cabin) <= safeRadius;
    bool wasInside = Vector2Distance(oldFeet, cabin) <= safeRadius;
    if (Night() && inside && !wasInside && progress != password)
    {
        Place(oldFeet);
        Vector2 outward = Vector2Normalize(Vector2Subtract(oldFeet, cabin));
        MovePlayer(Vector2Scale(outward, 52), fafaFrames[0].width * scale, fafaFrames[0].height * scale);
        Audio::play(Audio::Reject);
        rejection = 1.1f;
        return;
    }
    if (!Night() && inside != wasInside && todayKey != gateKey)
    {
        Place(oldFeet);
        Audio::play(Audio::Reject);
        rejection = 1.1f;
        return;
    }
    if (!inside && (stage == Stage::Brief || stage == Stage::Deliver))
    {
        Place(oldFeet);
        return;
    }
    if (stage == Stage::Gather && bag.complete())
        stage = Stage::Return;
    if (stage == Stage::Return && inside)
        stage = Stage::Deliver;
    if (!interact)
        return;
    bool near = Vector2Distance(feet, fifi) < 95;
    if (stage == Stage::Brief && near)
    {
        state = State::MorningChat;
        lineIndex = 0;
        lineTime = 0;
        Place({2000, 2100});
    }
    else if (stage == Stage::Gather)
    {
        if (day == managerDay && !bag.visited && Vector2Distance(feet, manager) < 100)
        {
            state = State::ManagerChat;
            lineIndex = 0;
            lineTime = 0;
            shots.clear();
            Place({manager.x - 128, manager.y});
        }
        else if (!bag.water && AtShore(feet))
        {
            bag.water = true;
            Audio::play(Audio::Water);
        }
    }
    else if (stage == Stage::Deliver && near)
    {
        for (auto &p : forest)
            p.hits = 0;
        duskStart = Darkness();
        stage = Stage::Dusk;
        state = State::Evening;
        lineIndex = 0;
        lineTime = sceneTime = 0;
        currentFrame = 0;
        Place({2010, 2100});
        shots.clear();
        wildlife.clear();
    }
    else if (Night())
    {
        if (progress != password)
        {
            if (auto *l = NearbyLetter(feet))
                Collect(*l);
        }
        else if (near)
        {
            todayKey = progress;
            if (day == totalDays)
            {
                state = State::Ending;
                lineIndex = 0;
                sceneTime = lineTime = 0;
                Place({2010, 2100});
                currentFrame = 0;
                stage = Stage::Brief;
                letters.clear();

                shots.clear();
                awakened = false;
            }
            else
            {
                ++day;
                Morning();
            }
        }
    }
}

void AdvanceDay(float dt)
{
    if (DayRun())
    {
        morningLeft = std::max(0.f, morningLeft - dt);
        if (morningLeft <= 0)
        {
            if (bag.complete() && Vector2Distance(Feet(), cabin) <= safeRadius)
                stage = Stage::Deliver;
            else
            {
                expired = true;
                state = State::Dead;
            }
        }
    }
    penalty = std::max(0.f, penalty - dt);
    if (!Night() || progress == password)
        return;
    remaining = std::max(0.f, remaining - dt);
    if (remaining <= 0)
    {
        expired = true;
        gateKey = password;
        state = State::Dead;
    }
}

void UpdateScene(float dt)
{
    sceneTime += dt;
    lineTime += dt;
    bool skip = IsKeyPressed(KEY_SPACE);
    if (lineTime >= Transition() && IsKeyPressed(KEY_ENTER))
    {
        ++lineIndex;
        lineTime = 0;
    }
    if (state == State::MorningChat || state == State::ManagerChat)
    {
        bool visiting = state == State::ManagerChat;
        int count = visiting ? int(meeting.size()) : int(mornings[day - 1].size());
        if (skip || lineIndex >= count)
        {
            if (visiting)
                bag.visited = true;
            stage = Stage::Gather;
            state = State::Playing;
        }
        return;
    }
    if (state == State::Ending)
    {
        // Cut from leaving home to approaching the office under the fade.
        bool arriving = sceneTime >= 2.f;
        float walk = Ease((sceneTime - (arriving ? 2.f : 0.f)) / 2.f);
        if (arriving)
        {
            Place(Vector2Lerp({office.x + 105, office.y + 155}, {manager.x - 120, manager.y}, walk));
            wifePosition = Vector2Lerp({office.x + 10, office.y + 143}, {manager.x - 215, manager.y - 12}, walk);
        }
        else
        {
            Place(Vector2Lerp({2010, 2100}, {1900, 2170}, walk));
            wifePosition = Vector2Lerp(fifi, {1980, 2170}, walk);
        }
        currentFrame = walk < 1 ? int(sceneTime * 8) % 2 : 0;
        if (lineIndex == 3)
            player.x += 4 * std::sin(lineTime * 23);
        if (skip || lineIndex >= int(std::size(ending)))
        {
            state = State::Won;
            sceneTime = 0;
        }
        return;
    }
    if (state == State::Evening)
    {
        if (skip || lineIndex >= int(evenings[day - 1].size()))
        {
            state = State::Playing;
            StartNight();
        }
        return;
    }
    if (skip || lineIndex >= int(std::size(opening)))
    {
        Morning();
        return;
    }
    float walk = Ease(sceneTime / 3);
    Vector2 a = Vector2Lerp({1980, 2350}, {2040, 2100}, walk);
    Vector2 b = Vector2Lerp({2060, 2350}, fifi, walk);
    currentFrame = walk < 1 ? int(sceneTime * 7) % 2 : 0;
    if (lineIndex == indoors)
    {
        Vector2 door = {1948, 1980};
        a = Vector2Lerp(a, door, Ease(lineTime / 1.6f));
        b = Vector2Lerp(b, door, Ease(lineTime / 1.38f));
        currentFrame = int(lineTime * 13) % 2;
        b.y -= std::abs(std::sin(lineTime * 15)) * 5;
    }
    Place(a);
    wifePosition = b;
}

void GameLoop()
{
    float dt = std::min(GetFrameTime(), 0.05f);
    bool wasScene = Cinematic();
    bool mouseFire = IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
#ifdef __EMSCRIPTEN__
    // A short click can begin and end between two animation frames.
    const bool clicked = EM_ASM_INT({
        const pressed = Module.shotPending;
        Module.shotPending = false;
        return pressed ? 1 : 0;
    });
    mouseFire = mouseFire || clicked;
#endif
    if (wasScene)
        UpdateScene(dt);
    else if ((state == State::Dead || state == State::Playing || state == State::Pause) && IsKeyPressed(KEY_R))
        StartStory();
    else if (state == State::Menu || state == State::Pause || state == State::Help)
        MenuInput();
    else if (state == State::Playing && IsKeyPressed(KEY_ESCAPE))
    {
        state = State::Pause;
        selection = 0;
    }
    else if ((state == State::Dead && IsKeyPressed(KEY_ESCAPE)) ||
             (state == State::Won && IsKeyPressed(KEY_ENTER)))
    {
        selection = 0;
        ResetQuest();
        state = State::Menu;
        selection = 0;
    }
    if (state == State::Playing && !wasScene)
        AdvanceDay(dt);
    if (state == State::Playing || Cinematic() || state == State::Menu)
        clockTime += dt;
    if (state == State::Won)
        sceneTime += dt;
    float w = fafaFrames[0].width * scale, h = fafaFrames[0].height * scale;
    if (state == State::Playing && !wasScene)
    {
        Vector2 direction = {};
        if (IsKeyDown(KEY_W))
            direction.y--;
        if (IsKeyDown(KEY_S))
            direction.y++;
        if (IsKeyDown(KEY_A))
            direction.x--;
        if (IsKeyDown(KEY_D))
            direction.x++;

        rejection = std::max(0.f, rejection - dt);
        Vector2 oldFeet = Feet();
        Vector2 old = player;
        MovePlayer(Vector2Scale(Vector2Normalize(direction), speed * dt), w, h);
        Stage before = stage;
        QuestStep(oldFeet, IsKeyPressed(KEY_E));
        thoughtTime = stage != before ? 1.7f : std::max(0.f, thoughtTime - dt);
        bool isMoving = player.x != old.x || player.y != old.y;
        if (isMoving && Night() && before == Stage::Letters)
            heading = Vector2Normalize(Vector2Subtract(player, old));
        bool safe = CheckCollisionPointCircle({player.x + w / 2, player.y + h}, cabin, safeRadius);
        UpdateWind(isMoving, safe, dt);
        // 2. Update walk animation only while moving
        if (isMoving)
        {
            animTimer += dt;
            if (animTimer >= stepInterval)
            {
                animTimer -= stepInterval;
                currentFrame = 1 - currentFrame; // Toggles between 0 and 1
            }
        }
        else
        {
            // Reset to standing pose when stopped
            currentFrame = 0;
            animTimer = 0.0f;
        }
    }
    Vector2 center = {player.x + w / 2, player.y + h / 2};
    Vector2 feet = {center.x, player.y + h};
    // Frame the cabin at home, then ease into tracking FAFA as he walks away.
    float follow = Clamp((Vector2Distance(feet, cabin) - 110.f) / (safeRadius - 110.f), 0.f, 1.f);
    follow = follow * follow * (3.f - 2.f * follow);
    Vector2 focus = Vector2Lerp(cabinCenter, center, follow);
    if (Cinematic())
        focus = {cabin.x + 25, std::max(cabin.y, feet.y - 140.f)};
    if (state == State::ManagerChat || state == State::Ending)
        focus = {feet.x + 12, feet.y - 100};
    ResizeView(focus);

    if (state == State::Playing && !wasScene)
    {
        Vector2 arrows = {};
        if (IsKeyDown(KEY_UP))
            arrows.y--;
        if (IsKeyDown(KEY_DOWN))
            arrows.y++;
        if (IsKeyDown(KEY_LEFT))
            arrows.x--;
        if (IsKeyDown(KEY_RIGHT))
            arrows.x++;
        // The last aiming device stays active even as the camera follows Fafa.
        if (arrows.x || arrows.y)
        {
            mouseAim = false;
            aim = Vector2Normalize(arrows);
        }
        else if (Vector2LengthSqr(GetMouseDelta()) > 0)
            mouseAim = true;
        if (mouseFire)
            mouseAim = true;
        if (mouseAim)
        {
            Vector2 target = GetScreenToWorld2D(GetMousePosition(), camera);
            Vector2 direction = Vector2Subtract(target, center);
            if (Vector2LengthSqr(direction) > 1)
                aim = Vector2Normalize(direction);
        }
        reload -= dt;
        if ((mouseFire || IsKeyDown(KEY_SPACE)) && reload <= 0 && Vector2Distance(feet, cabin) > safeRadius &&
            !BlockedShot(center, center) && (Night() || (stage != Stage::Brief && stage != Stage::Deliver)))
        {
            shots.push_back({center, Vector2Scale(aim, 560), false});
            Audio::play(Audio::Fire);
            reload = 0.24f;
        }
        pickup.age += dt;
        MoveWildlife(center, dt);
        UpdateSpirits(center, dt);
        Stage beforeShots = stage;
        UpdateShots(center, dt);
        if (beforeShots != stage)
            thoughtTime = 1.7f;
    }

    Audio::update(dt);
    Camera2D view = camera;
    if (state == State::Playing && rejection > .85f)
    {
        view.offset.x += GetRandomValue(-7, 7);
        view.offset.y += GetRandomValue(-5, 5);
    }
    BeginDrawing();
    BeginMode2D(view);
    DrawWorld();
    DrawRectangle(0, 0, worldSize, worldSize, Fade({15, 12, 66, 255}, Darkness() * .54f));
    if (DayRun() || stage == Stage::Deliver || state == State::Evening)
        DrawRectangle(0, 0, worldSize, worldSize, Fade(ORANGE, .19f * std::sin(PI * Darkness())));
    DrawLights();
    if (state == State::Ending && lineIndex >= 5)
    {
        Vector2 pos = Vector2Lerp(Feet(), manager, lineIndex == 5 ? Ease(lineTime / .85f) : 1);
        DrawArt(keysArt, {pos.x, pos.y - 16}, 24, WHITE);
    }
    if (state == State::Intro || state == State::Evening)
    {
        float dark = Darkness();
        if (state == State::Intro && lineIndex < sunrise)
            DrawRectangle(0, 0, worldSize, worldSize, Fade({255, 138, 54, 255}, .21f * (1 - dark)));
        float alpha = Ease((dark - .55f) / .45f);
        if (alpha > 0)
        {
            Vector2 base = {cabin.x - 303 + 18 * std::sin(clockTime),
                            cabin.y + 45 * std::cos(clockTime * .8f)};
            DrawArt(enemyArt, base, 76, Fade(WHITE, alpha));
        }
    }
    DrawRound(center, feet);
    DrawPickup(center);
    EndMode2D();
    BeginMode2D(ui);
    if (Darkness() > 0)
        DrawTexturePro(vignette, {0, 0, 512, 512}, {400 - uiHalfW, 300 - uiHalfH, uiHalfW * 2, uiHalfH * 2},
                       {}, 0, Fade(WHITE, Darkness()));
    if (state == State::Menu || state == State::Pause || state == State::Help)
        DrawMenu();
    else
        DrawHUD(feet);
    EndMode2D();
    if (state == State::Ending && sceneTime < 3.f)
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(),
                      Fade(BLACK, Ease(1.f - std::fabs(sceneTime - 2.f))));
    EndDrawing();
}

int main()
{
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(screenWidth, screenHeight, "PasswordNotFound");

    fafaFrames[0] = LoadArt("Art/fafa.png", {255, 241, 199, 255}, 387);
    fafaFrames[1] = LoadArt("Art/fafa-mirrored.png", {255, 241, 199, 255}, 387);
    house = LoadArt("Art/Cabin.png", {226, 166, 103, 255});
    tree = LoadArt("Art/tree.png", {66, 138, 113, 255});
    wind = LoadArt("Art/wind.png", BLANK, 74);
    grass = LoadArt("Art/grass.png");
    if (!LoadRoundArt() || !IsTextureValid(fafaFrames[0]) || !IsTextureValid(fafaFrames[1]) ||
        !IsTextureValid(house) || !IsTextureValid(tree) || !IsTextureValid(grass) || !IsTextureValid(wind))
    {
        TraceLog(LOG_ERROR, "Missing artwork. Run from the project directory.");
        CloseWindow();
        return 1;
    }

    camera.offset = {screenWidth / 2.0f, screenHeight / 2.0f};
    camera.zoom = 1;
    CreateForest();
    ResetQuest();
    state = State::Menu;
    SetExitKey(KEY_NULL);
    Audio::init();

#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop(GameLoop, 0, 1);
#else
    SetTargetFPS(60);

    while (!quitGame && !WindowShouldClose())
        GameLoop();

    Audio::close();
    for (auto t : {managerArt, officeArt, keysArt, creditsArt, vignette})
        UnloadTexture(t);
    UnloadTexture(windowArt);
    for (auto t : lower)
        UnloadTexture(t);
    UnloadImage(waterMask);
    for (auto t : {keyBox, dayBox, board, bubbleLeft, bubbleRight, thinkLeft, thinkRight, bottom})
        UnloadTexture(t);
    for (auto t : alphabet)
        UnloadTexture(t);
    for (auto t : {enemyArt, bullet, spiritBullet, deadArt, gameArt, overArt, wife, lake, gun, bucket,
                   emptyBucket, duckLand, duckSwim, deer1, deer2, pnf})
        UnloadTexture(t);
    UnloadTexture(house);
    UnloadTexture(tree);
    UnloadTexture(grass);
    UnloadTexture(wind);
    UnloadTexture(fafaFrames[0]);
    UnloadTexture(fafaFrames[1]);
    CloseWindow();
#endif

    return 0;
}
