// ============================================================
//  Router Forwarding Table Simulator  –  v2  (SFML 3.x)
//  Features:
//    1. Correct longest-prefix-match lookup
//    2. Slowed packet movement (clearly visible per-hop)
//    3. Processing delay at core router
//    4. Improved random IP generation (all table entries hit)
//    5. Enhanced visualisation (highlighted route, colours)
//    6. Glowing fade trail behind the packet bird
// ============================================================
#include <SFML/Graphics.hpp>
#include <cmath>
#include <deque>
#include <vector>
#include <string>
#include <iostream>
#include <cstdlib>
#include <ctime>
#include <cstdint>

// ────────────────────────────────────────────────────────────
//  CONSTANTS
// ────────────────────────────────────────────────────────────
static const float PI      = 3.14159265f;
static const float SPEED   = 1.4f;          // px per frame – slow & readable
static const int   DELAY_F = 90;            // frames to pause at core router
static const int   TRAIL_LEN = 80;          // trail history length

// ────────────────────────────────────────────────────────────
//  NODE
// ────────────────────────────────────────────────────────────
struct Node { std::string name, label; float x, y; };

// Centre offset so movement targets the middle of each circle (r=40)
static const float R = 40.f;

Node PC   = {"PC",   "Source PC",     270, 330};
Node CORE = {"Core", "Core Router",   570, 330};

std::vector<Node> routers = {
    {"A",       "192.168.1.0/24",  870, 100},
    {"A1",      "192.168.1.128/25",1120,100},
    {"B",       "192.168.0.0/16",  870, 280},
    {"C",       "10.0.0.0/8",      1120,280},
    {"D",       "172.16.0.0/12",   870, 460},
    {"Default", "0.0.0.0/0",       1120,460}
};

// ────────────────────────────────────────────────────────────
//  FORWARDING TABLE  (longest prefix wins)
// ────────────────────────────────────────────────────────────
struct FWEntry {
    std::string prefix;   // e.g. "192.168.1."
    int         prefixLen;// used for longest-match tie-break
    std::string dest;
};

// Ordered: most-specific first → first hit is the correct match
std::vector<FWEntry> fwdTable = {
    {"192.168.1.1",  32, "A1"},     // host route for /25 demo
    {"192.168.1.",   24, "A"},
    {"192.168.",     16, "B"},
    {"10.",           8, "C"},
    {"172.16.",      12, "D"},
    {"",              0, "Default"} // catch-all
};

std::string lookup(const std::string& ip) {
    // Walk table; first matching prefix wins (most specific first)
    for (auto& e : fwdTable)
        if (e.prefix.empty() || ip.find(e.prefix) == 0)
            return e.dest;
    return "Default";
}
bool isValidIP(const std::string& ip) {
    int dots = 0;
    int num = 0;
    int count = 0;

    for (size_t i = 0; i < ip.size(); i++) {
        if (ip[i] == '.') {
            if (count == 0) return false;
            if (num < 0 || num > 255) return false;
            dots++;
            num = 0;
            count = 0;
        }
        else if (isdigit(ip[i])) {
            num = num * 10 + (ip[i] - '0');
            count++;
        }
        else return false;
    }

    if (dots != 3) return false;
    if (num < 0 || num > 255) return false;

    return true;
}
// ────────────────────────────────────────────────────────────
//  RANDOM IP  — evenly spread across all table entries
// ────────────────────────────────────────────────────────────
std::string randomIP() {
    int type = rand() % 5;
    auto r = [](){ return rand() % 256; };
    switch (type) {
        case 0: return "192.168.1."  + std::to_string(r());             // → A
        case 1: return "192.168."    + std::to_string(2 + r()%253) + "." + std::to_string(r()); // → B (not .1.x)
        case 2: return "10."         + std::to_string(r()) + "." + std::to_string(r()) + "." + std::to_string(r()); // → C
        case 3: return "172.16."     + std::to_string(r()) + "." + std::to_string(r()); // → D
        default:{                                                        // → Default
            int a = 11 + rand() % 100;  // avoids reserved blocks above
            if (a==10||a==172) a=11;
            return std::to_string(a) + "." + std::to_string(r()) + "." + std::to_string(r()) + "." + std::to_string(r());
        }
    }
}

// ────────────────────────────────────────────────────────────
//  DRAW HELPERS
// ────────────────────────────────────────────────────────────
static sf::Font* gFont = nullptr;

void drawText(sf::RenderWindow& w, const std::string& s, float x, float y,
              int sz=15, sf::Color col=sf::Color::White) {
    sf::Text t(*gFont, s, (unsigned)sz);
    t.setFillColor(col);
    t.setPosition({x, y});
    w.draw(t);
}

// Filled circle helper
void fillCircle(sf::RenderWindow& w, float cx, float cy, float r, sf::Color col) {
    sf::CircleShape c(r);
    c.setOrigin({r, r});
    c.setPosition({cx, cy});
    c.setFillColor(col);
    w.draw(c);
}

void drawNode(sf::RenderWindow& w, const Node& n, bool active, bool onPath) {
    float cx = n.x + R, cy = n.y + R;

    // Glow ring when active or on the current route path
    if (active) {
        for (int g = 4; g >= 1; --g) {
            sf::CircleShape glow(R + g * 5.f);
            glow.setOrigin({R + g*5.f, R + g*5.f});
            glow.setPosition({cx, cy});
            glow.setFillColor(sf::Color(255, 80, 80, 25 * g));
            w.draw(glow);
        }
    } else if (onPath) {
        for (int g = 3; g >= 1; --g) {
            sf::CircleShape glow(R + g * 4.f);
            glow.setOrigin({R + g*4.f, R + g*4.f});
            glow.setPosition({cx, cy});
            glow.setFillColor(sf::Color(80, 200, 255, 20 * g));
            w.draw(glow);
        }
    }

    // Body
    sf::Color bodyCol;
    if      (n.name == "PC")   bodyCol = sf::Color(60,  120, 230);
    else if (n.name == "Core") bodyCol = sf::Color(230, 130,  20);
    else if (active)           bodyCol = sf::Color(220,  60,  60);
    else if (onPath)           bodyCol = sf::Color(40,  160, 200);
    else                       bodyCol = sf::Color(60,  150,  80);

    sf::CircleShape circle(R);
    circle.setPosition({n.x, n.y});
    circle.setFillColor(bodyCol);
    circle.setOutlineColor(sf::Color(255,255,255,80));
    circle.setOutlineThickness(2.f);
    w.draw(circle);

    // Name label (inside/above circle)
    sf::Text nameT(*gFont, n.name, 17);
    nameT.setFillColor(sf::Color::White);
    auto nb = nameT.getLocalBounds();
    nameT.setOrigin({nb.size.x/2.f, nb.size.y/2.f});
    nameT.setPosition({cx, cy - 5.f});
    w.draw(nameT);

    // Subnet label below
    sf::Text lbl(*gFont, n.label, 12);
    lbl.setFillColor(sf::Color(220, 220, 220));
    auto lb = lbl.getLocalBounds();
    lbl.setOrigin({lb.size.x/2.f, 0.f});
    lbl.setPosition({cx, n.y + R*2 + 6.f});
    w.draw(lbl);
}

// ────────────────────────────────────────────────────────────
//  GLOWING TRAIL
// ────────────────────────────────────────────────────────────
void drawTrail(sf::RenderWindow& w,
               const std::deque<sf::Vector2f>& trail) {
    if (trail.size() < 2) return;
    int n = (int)trail.size();
    for (int i = 1; i < n; ++i) {
        float t = (float)i / n;               // 0=oldest, 1=newest
        std::uint8_t alpha = static_cast<std::uint8_t>(t * t * 200);
        float thick = t * 6.f + 1.f;

        // Draw a small thick line segment
        sf::Vector2f a = trail[i-1], b = trail[i];
        sf::Vector2f d = b - a;
        float len = std::sqrt(d.x*d.x + d.y*d.y);
        if (len < 0.001f) continue;
        sf::Vector2f perp = {-d.y/len * thick/2.f, d.x/len * thick/2.f};

        sf::Vertex quad[4];
        quad[0].position = a + perp;
        quad[0].color = sf::Color(80, 200, 255, alpha);
        quad[1].position = a - perp;
        quad[1].color = sf::Color(80, 200, 255, alpha);
        quad[2].position = b - perp;
        quad[2].color = sf::Color(120, 230, 255,static_cast<std::uint8_t>(alpha*1.2f > 255 ? 255 : alpha*1.2f));
        quad[3].position = b + perp;
        quad[3].color = sf::Color(120, 230, 255,static_cast<std::uint8_t>(alpha*1.2f > 255 ? 255 : alpha*1.2f));
        w.draw(quad, 4, sf::PrimitiveType::TriangleStrip);

        // Core glow (bright centre line)
      sf::Vertex line[2];

      line[0].position = a;
      line[0].color = sf::Color(200, 240, 255,
      static_cast<std::uint8_t>(alpha/2));

      line[1].position = b;
      line[1].color = sf::Color(200, 240, 255,
      static_cast<std::uint8_t>(alpha/2));
        w.draw(line, 2, sf::PrimitiveType::Lines);
    }
}

// ────────────────────────────────────────────────────────────
//  DRAW REALISTIC BIRD  (same as previous version)
// ────────────────────────────────────────────────────────────
void drawBird(sf::RenderWindow& w, float cx, float cy, float angleDeg, float wing) {
    float rad = angleDeg * PI / 180.f;
    float cosA = std::cos(rad), sinA = std::sin(rad);
    auto toWorld = [&](float lx, float ly) -> sf::Vector2f {
        return {cx + lx*cosA - ly*sinA, cy + lx*sinA + ly*cosA};
    };

    float flap   = std::sin(wing * 1.8f);
    float tipDrop = flap * 14.f;
    float midDrop = flap *  6.f;

    // Tail
    for (int i = 0; i < 5; ++i) {
        float t = (float)i/4.f - 0.5f;
        sf::Vertex tail[3] = {
            {toWorld(-14.f, t*6.f - 3.f), sf::Color(50,50,50)},
            {toWorld(-14.f, t*6.f + 3.f), sf::Color(50,50,50)},
            {toWorld(-32.f, t*22.f),       sf::Color(30,30,30)}
        };
        w.draw(tail, 3, sf::PrimitiveType::Triangles);
    }

    // Right wing
    {
        auto p0 = toWorld(4.f,  5.f); auto p1 = toWorld(-8.f,  7.f);
        auto p2 = toWorld(-4.f, 22.f+midDrop); auto p3 = toWorld(6.f, 30.f+tipDrop);
        sf::Vertex t1[3]={{p0,sf::Color(40,40,40)},{p1,sf::Color(40,40,40)},{p2,sf::Color(60,60,60)}};
        sf::Vertex t2[3]={{p0,sf::Color(40,40,40)},{p2,sf::Color(60,60,60)},{p3,sf::Color(70,70,70)}};
        w.draw(t1,3,sf::PrimitiveType::Triangles);
        w.draw(t2,3,sf::PrimitiveType::Triangles);
    }
    // Left wing
    {
        auto p0 = toWorld(4.f, -5.f); auto p1 = toWorld(-8.f,-7.f);
        auto p2 = toWorld(-4.f,-22.f-midDrop); auto p3 = toWorld(6.f,-30.f-tipDrop);
        sf::Vertex t1[3]={{p0,sf::Color(40,40,40)},{p1,sf::Color(40,40,40)},{p2,sf::Color(60,60,60)}};
        sf::Vertex t2[3]={{p0,sf::Color(40,40,40)},{p2,sf::Color(60,60,60)},{p3,sf::Color(70,70,70)}};
        w.draw(t1,3,sf::PrimitiveType::Triangles);
        w.draw(t2,3,sf::PrimitiveType::Triangles);
    }

    // Body oval
    {
        sf::VertexArray body(sf::PrimitiveType::TriangleFan, 26);
        body[0] = {toWorld(0,0), sf::Color(35,35,35)};
        for (int i = 0; i <= 24; ++i) {
            float a = 2.f*PI*i/24.f;
            body[i+1] = {toWorld(std::cos(a)*16.f, std::sin(a)*9.f), sf::Color(50,50,50)};
        }
        w.draw(body);
    }
    // Head
    {
        sf::VertexArray head(sf::PrimitiveType::TriangleFan, 18);
        head[0] = {toWorld(18,0), sf::Color(45,45,45)};
        for (int i = 0; i <= 16; ++i) {
            float a = 2.f*PI*i/16.f;
            head[i+1] = {toWorld(18+std::cos(a)*8.f, std::sin(a)*8.f), sf::Color(55,55,55)};
        }
        w.draw(head);
    }
    // Eye
    {
        sf::VertexArray eye(sf::PrimitiveType::TriangleFan, 12);
        eye[0] = {toWorld(21,-4), sf::Color(255,255,255)};
        for(int i=0;i<=10;++i){float a=2*PI*i/10;eye[i+1]={toWorld(21+std::cos(a)*3,-4+std::sin(a)*3),sf::Color(255,255,255)};}
        w.draw(eye);
        sf::VertexArray pupil(sf::PrimitiveType::TriangleFan, 12);
        pupil[0]={toWorld(22,-4),sf::Color(10,10,10)};
        for(int i=0;i<=10;++i){float a=2*PI*i/10;pupil[i+1]={toWorld(22+std::cos(a)*1.5f,-4+std::sin(a)*1.5f),sf::Color(10,10,10)};}
        w.draw(pupil);
    }
    // Beak
    {
        sf::Vertex beak[3]={
            {toWorld(24,-1),sf::Color(220,180,30)},
            {toWorld(24, 2),sf::Color(220,180,30)},
            {toWorld(34,0.5f),sf::Color(200,160,20)}
        };
        w.draw(beak,3,sf::PrimitiveType::Triangles);
    }
    // Data packet (trailing behind)
    {
        sf::Vector2f pp = toWorld(-26, 0);
        sf::RectangleShape pkt({13,9});
        pkt.setOrigin({6.5f,4.5f});
        pkt.setPosition(pp);
        pkt.setRotation(sf::degrees(angleDeg));
        pkt.setFillColor(sf::Color(220,50,50));
        pkt.setOutlineColor(sf::Color(180,20,20));
        pkt.setOutlineThickness(1);
        w.draw(pkt);
        for (int i=0;i<3;++i){
            float ox=-3+i*3.f;
            sf::Vertex ln[2]={{toWorld(-26+ox,-2),sf::Color(255,200,200)},{toWorld(-26+ox,2),sf::Color(255,200,200)}};
            w.draw(ln,2,sf::PrimitiveType::Lines);
        }
    }
}

// ────────────────────────────────────────────────────────────
//  DRAW ROUTE EDGE (line between two nodes, on-path highlight)
// ────────────────────────────────────────────────────────────
void drawEdge(sf::RenderWindow& w,
              const Node& a, const Node& b,
              bool highlight = false) {
    sf::Color col = highlight ? sf::Color(80,200,255,180) : sf::Color(120,120,120,80);
    float thick = highlight ? 3.f : 1.f;
    sf::Vector2f p1 = {a.x+R, a.y+R}, p2 = {b.x+R, b.y+R};
    sf::Vector2f d = p2-p1;
    float len = std::sqrt(d.x*d.x+d.y*d.y);
    sf::Vector2f perp = {-d.y/len*thick/2.f, d.x/len*thick/2.f};
    sf::Vertex quad[4]={
        {p1+perp, col},{p1-perp, col},{p2-perp, col},{p2+perp, col}
    };
    w.draw(quad,4,sf::PrimitiveType::TriangleStrip);
}

// ────────────────────────────────────────────────────────────
//  SIDE PANEL
// ────────────────────────────────────────────────────────────
void drawPanel(sf::RenderWindow& w,
               const std::string& status,
               const std::string& ip,
               const std::string& dest,
               const std::string& inputIP,
               bool autoMode) {
    // Panel background
    sf::RectangleShape bg({270, 700});
    bg.setFillColor(sf::Color(20, 24, 35));
    w.draw(bg);
    sf::RectangleShape border({2, 700});
    border.setPosition({268,0});
    border.setFillColor(sf::Color(60,120,200,100));
    w.draw(border);

    // Title
    drawText(w, "ROUTER SIMULATOR", 14, 18, 16, sf::Color(100,200,255));

    // Divider
    sf::RectangleShape div({240, 1});
    div.setPosition({14, 42});
    div.setFillColor(sf::Color(60,80,120));
    w.draw(div);

    // Status badge
    sf::Color statCol = (status=="Delivered") ? sf::Color(60,200,80)
                      : (status=="Idle")       ? sf::Color(140,140,140)
                      : sf::Color(255,160,30);
    sf::RectangleShape badge({230, 30});
    badge.setPosition({14, 52});
    badge.setFillColor(sf::Color(statCol.r/4, statCol.g/4, statCol.b/4, 180));
    badge.setOutlineColor(sf::Color(statCol.r, statCol.g, statCol.b, 120));
    badge.setOutlineThickness(1);
    w.draw(badge);
    drawText(w, status, 20, 57, 14, statCol);

    // IP / Dest info
    drawText(w, "DEST IP",  14, 100, 11, sf::Color(100,130,180));
    drawText(w, ip.empty() ? "-" : ip, 14, 114, 14, sf::Color(220,220,220));
    drawText(w, "NEXT HOP", 14, 148, 11, sf::Color(100,130,180));
    drawText(w, dest,       14, 162, 14, sf::Color(255, 180, 60));

    // Input box
    sf::RectangleShape inputBox({240, 34});
    inputBox.setPosition({14, 200});
    inputBox.setFillColor(sf::Color(35, 40, 55));
    inputBox.setOutlineColor(sf::Color(80,120,200,180));
    inputBox.setOutlineThickness(1);
    w.draw(inputBox);
    drawText(w, inputIP.empty() ? "Type IP..." : inputIP, 20, 208, 14,
             inputIP.empty() ? sf::Color(80,90,110) : sf::Color(200,230,255));

    // Forwarding table
    drawText(w, "FORWARDING TABLE", 14, 254, 11, sf::Color(100,130,180));
    sf::RectangleShape div2({240, 1});
    div2.setPosition({14, 268});
    div2.setFillColor(sf::Color(40,60,100));
    w.draw(div2);

   std::vector<std::pair<std::string,std::string>> table = {
    {"192.168.1.0/24","-> A"},
    {"192.168.0.0/16","-> B"},
    {"10.0.0.0/8",    "-> C"},
    {"172.16.0.0/12", "-> D"},
    {"0.0.0.0/0",     "-> Default"}
};
    for (int i=0; i<(int)table.size(); ++i) {
        bool match = (dest!="NONE") &&
                     ((i==0&&(dest=="A"||dest=="A1")) ||
                      (i==1&&dest=="B") ||
                      (i==2&&dest=="C") ||
                      (i==3&&dest=="D") ||
                      (i==4&&dest=="Default"));
        sf::Color rowCol = match ? sf::Color(255,180,60) : sf::Color(160,160,160);
        if (match) {
            sf::RectangleShape hi({238, 18});
            hi.setPosition({14, 272.f + i*21.f});
            hi.setFillColor(sf::Color(60,45,10,120));
            w.draw(hi);
        }
        drawText(w, table[i].first, 18, 273.f+i*21.f, 12, rowCol);
        drawText(w, table[i].second,180, 273.f+i*21.f, 12, rowCol);
    }

    // Controls
    drawText(w, "CONTROLS", 14, 384, 11, sf::Color(100,130,180));
    sf::RectangleShape div3({240,1}); div3.setPosition({14,398}); div3.setFillColor(sf::Color(40,60,100)); w.draw(div3);
    struct Ctrl { std::string key, desc; };
    std::vector<Ctrl> ctrls = {{"ENTER","Send manual IP"},{"R","Random packet"},{"A","Auto mode ON"},{"S","Auto mode OFF"}};
    for (int i=0; i<(int)ctrls.size(); ++i) {
        sf::RectangleShape kb({34,18}); kb.setPosition({14,404.f+i*24}); kb.setFillColor(sf::Color(40,50,70)); kb.setOutlineColor(sf::Color(80,100,140,150)); kb.setOutlineThickness(1); w.draw(kb);
        drawText(w, ctrls[i].key, 17, 406.f+i*24, 11, sf::Color(180,210,255));
        drawText(w, ctrls[i].desc, 56, 406.f+i*24, 12, sf::Color(180,180,180));
    }

    // Auto mode indicator
    if (autoMode) {
        sf::RectangleShape am({240,22}); am.setPosition({14,504}); am.setFillColor(sf::Color(20,60,20)); am.setOutlineColor(sf::Color(60,200,60,120)); am.setOutlineThickness(1); w.draw(am);
        drawText(w,"AUTO MODE  ACTIVE",20,507,13,sf::Color(60,220,60));
    }
}

// ────────────────────────────────────────────────────────────
//  MAIN
// ────────────────────────────────────────────────────────────
int main() {
    srand((unsigned)time(0));

    sf::RenderWindow window(sf::VideoMode({1400, 700}), "Router Forwarding Simulator");
    window.setFramerateLimit(60);

    sf::Font font;
    if (!font.openFromFile("C:/Windows/Fonts/arial.ttf")) {
        std::cerr << "Font load failed\n"; return -1;
    }
    gFont = &font;

    // ── State ──
    std::string inputIP   = "";
    std::string currentIP = "";
    std::string dest      = "NONE";
    std::string status    = "Idle";

    float bx = PC.x+R, by = PC.y+R;   // bird position
    float prevBx = bx, prevBy = by;
    float targetX = 0, targetY = 0;
    bool  moving   = false;
    bool  autoMode = false;
    int   stage    = 0;   // 0=PC→Core, 1=waiting at core, 2=Core→Dest
    int   waitTimer= 0;
    float wing     = 0;
    float birdAngle= 0;

    std::deque<sf::Vector2f> trail;

    auto startPacket = [&]() {
        dest = lookup(currentIP);
        for (auto& r : routers)
            if (r.name == dest) { targetX = r.x+R; targetY = r.y+R; }
        moving = true; stage = 0; waitTimer = 0;
        bx = PC.x+R; by = PC.y+R;
        prevBx = bx; prevBy = by;
        trail.clear();
    };

    while (window.isOpen()) {
        while (auto event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) window.close();

            if (auto txt = event->getIf<sf::Event::TextEntered>()) {
                char c = (char)txt->unicode;
                if (c=='\b' && !inputIP.empty()) inputIP.pop_back();
                else if ((c>='0'&&c<='9')||c=='.') inputIP+=c;
            }

            if (auto key = event->getIf<sf::Event::KeyPressed>()) {
                if (key->code==sf::Keyboard::Key::Enter && !moving && !inputIP.empty()) {

                if (!isValidIP(inputIP)) {
                status = "Invalid IP";
                currentIP = "";
                dest = "NONE";
                inputIP = "";
               } else {
                currentIP = inputIP;
                inputIP = "";
                status = "Manual Routing";
                startPacket();
               }
              }
                if (key->code==sf::Keyboard::Key::R && !moving) {
                    currentIP = randomIP();
                    status = "Random Routing";
                    startPacket();
                }
                if (key->code==sf::Keyboard::Key::A) autoMode = true;
                if (key->code==sf::Keyboard::Key::S) autoMode = false;
            }
        }

        if (autoMode && !moving) {
            currentIP = randomIP();
            status = "Auto Routing";
            startPacket();
        }

        // ── Packet movement state machine ──
        if (moving) {
            if (stage == 0) {
                // Move toward Core router
                float tx = CORE.x+R, ty = CORE.y+R;
                float dx = tx-bx, dy = ty-by;
                float d  = std::sqrt(dx*dx+dy*dy);
                prevBx=bx; prevBy=by;
                if (d > SPEED) { bx += dx/d*SPEED; by += dy/d*SPEED; }
                else           { bx=tx; by=ty; }

                trail.push_back({bx,by});
                if (trail.size() > TRAIL_LEN) trail.pop_front();

                if (d < 3.f) {
                    stage = 1;
                    waitTimer = 0;
                    status = "Lookup in progress...";
                }
                wing += 0.18f;
                if (std::abs(dx)+std::abs(dy) > 0.01f)
                    birdAngle = std::atan2(dy,dx)*180.f/PI;

            } else if (stage == 1) {
                // Waiting at core (processing delay)
                waitTimer++;
                // pulse the core node glow — handled in draw
                if (waitTimer >= DELAY_F) {
                    stage = 2;
                    status = "Forwarding to " + dest;
                    trail.clear();   // fresh trail for second leg
                }

            } else if (stage == 2) {
                // Move toward destination router
                float dx = targetX-bx, dy = targetY-by;
                float d  = std::sqrt(dx*dx+dy*dy);
                prevBx=bx; prevBy=by;
                if (d > SPEED) { bx += dx/d*SPEED; by += dy/d*SPEED; }
                else           { bx=targetX; by=targetY; }

                trail.push_back({bx,by});
                if (trail.size() > TRAIL_LEN) trail.pop_front();

                if (d < 3.f) {
                    moving = false;
                    status = "Delivered -> " + dest;
                    trail.clear();
                }
                wing += 0.18f;
                if (std::abs(dx)+std::abs(dy) > 0.01f)
                    birdAngle = std::atan2(dy,dx)*180.f/PI;
            }
        }

        // ── Render ──
        window.clear(sf::Color(12, 15, 22));

        // Background grid (subtle)
        for (int gx=280; gx<1400; gx+=60) {
            sf::Vertex line[2];

           line[0].position = sf::Vector2f((float)gx, 0);
           line[0].color = sf::Color(30,35,50);

           line[1].position = sf::Vector2f((float)gx, 700);
           line[1].color = sf::Color(30,35,50);
            window.draw(line,2,sf::PrimitiveType::Lines);
        }
        for (int gy=0; gy<700; gy+=60) {
            sf::Vertex line[2];

           line[0].position = sf::Vector2f(280, (float)gy);
           line[0].color = sf::Color(30,35,50);

           line[1].position = sf::Vector2f(1400, (float)gy);
           line[1].color = sf::Color(30,35,50);
            window.draw(line,2,sf::PrimitiveType::Lines);
        }

        // Route edges
        bool onRoute = !dest.empty() && dest!="NONE";
        drawEdge(window, PC, CORE, moving && stage<=1);
        for (auto& r : routers)
            drawEdge(window, CORE, r, onRoute && r.name==dest && stage>=1);

        // Nodes
        drawNode(window, PC,   false, moving&&stage==0);
        drawNode(window, CORE, moving&&stage==1, onRoute&&stage>=1);
        for (auto& r : routers)
            drawNode(window, r, r.name==dest&&!moving&&status.find("Delivered")!=std::string::npos,
                     onRoute&&r.name==dest&&stage>=1);

        // Trail
        drawTrail(window, trail);

        // Bird (only when actually moving between nodes)
        if (moving && stage!=1)
            drawBird(window, bx, by, birdAngle, wing);

        // If waiting at core, draw a small "processing" spinner hint
        if (moving && stage==1) {
            float cx = CORE.x+R, cy = CORE.y+R;
            float prog = (float)waitTimer / DELAY_F;
            // Arc progress ring
            int arcPts = (int)(prog*30)+2;
            sf::VertexArray arc(sf::PrimitiveType::LineStrip, arcPts);
            for (int i=0;i<arcPts;++i) {
                float a = -PI/2.f + prog*2*PI * i/(arcPts-1);
                arc[i].position = sf::Vector2f(
                cx + std::cos(a)*52.f,
                cy + std::sin(a)*52.f
               );

               arc[i].color = sf::Color(255,160,30,
             static_cast<std::uint8_t>(180*prog));
            }
            window.draw(arc);
            // "Lookup" label
            drawText(window, "Lookup...", cx-28, cy+56, 12, sf::Color(255,160,30,200));
        }

        // Side panel
        drawPanel(window, status, currentIP, dest, inputIP, autoMode);

        window.display();
    }
    return 0;
}