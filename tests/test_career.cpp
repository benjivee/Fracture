#include "game/district.h"
#include "game/work.h"
#include "tools/mender.h"
#include <algorithm>
#include <cstdio>
#include <doctest.h>
#include <map>
using namespace fr;

namespace {
// Plays a challenge the way a player would, without the keyboard: blasts, blows and cuts at chosen spots.
struct Site {
    Physics p;
    Destruction d{p};
    District k{p, d};
    Work w;
    Breaker b{p, d};
    Grabber g{p};
    Mender m{p, d};
    glm::vec3 me{0};                                          // the player's eyes
    Aim aim{};
    Tool tool = Tool::Hands;
    bool held = false;
    Work::Seen seen;
    Site() { k.build(); }
    const Challenge& find(const char* id) { return *std::find_if(challenges().begin(), challenges().end(), [&](auto& j) { return std::string(j.id) == id; }); }
    void begin(const char* id) { w.begin(find(id), d); b.hammerForce = Power::hammer; b.chargeSize = Power::charge; b.cutSpeed = Power::cutter; m.speed = Power::mender; g.gunPower = Power::gun; }
    std::vector<int> whole() const {
        std::vector<int> n = d.missing();
        for (size_t i = 0; i < n.size(); ++i) n[i] = d.sites()[i].planned - n[i];
        return n;
    }
    void run(float seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 60) && (w.active() || !w.challenge()); ++i) {
            g.step(aim, 0); b.step(tool, aim, held && tool != Tool::Repair); m.step(aim, held && tool == Tool::Repair);
            k.step(); p.step(); d.step(); w.fly(p);
            seen.dt += Physics::kStep;
            if (i % 20 == 19 && w.challenge()) { w.step(seen, whole()); seen.dt = 0; }
        }
    }
    void blast(glm::vec3 at, float kg = Power::charge) { ++seen.placed; seen.acted = true; d.explode(at, kg); run(0.1f); }
    int site(const std::string& name) const { for (size_t i = 0; i < d.sites().size(); ++i) if (d.sites()[i].name == name) return static_cast<int>(i); return -1; }
    // The hardest working parts that can be reached from the ground, well apart: what the scanner shows in red.
    std::vector<glm::vec3> weak(const char* name, size_t n, glm::vec3 away = glm::vec3(0), float apart = 3, float top = 3.2f) const {
        const int s = site(name);
        std::vector<std::pair<float, glm::vec3>> all;
        const glm::vec3 c = d.sites()[size_t(s)].centre;
        for (ObjectId i = 0; i < p.objects().size(); ++i) {
            const Object& o = p.objects()[i];
            if (!o.alive || !d.isStanding(i) || d.siteOf(i) != s || o.curr.pos.y - o.desc.size.y / 2 > 1.2f || o.curr.pos.y < 0.4f || o.desc.size.y < 0.8f) continue;
            glm::vec3 at = o.curr.pos;
            at.y = std::clamp(at.y, 0.5f, std::min(top, 1.2f));
            const glm::vec3 out = glm::normalize(glm::vec3(c.x - at.x, 0, c.z - at.z) + glm::vec3(1e-3f));
            const float half = std::min(o.desc.size.x, o.desc.size.z) / 2;
            all.push_back({d.load(i) * std::sqrt(o.desc.size.x * o.desc.size.z) + glm::dot(at - c, away), at + out * (half + 0.05f)});
        }
        std::sort(all.begin(), all.end(), [](auto& a, auto& b) { return a.first > b.first; });
        std::vector<glm::vec3> r;
        for (auto& [v, at] : all) if (r.size() < n && std::all_of(r.begin(), r.end(), [&](auto& q) { return glm::distance(q, at) > apart; })) r.push_back(at);
        return r;
    }
    void look(glm::vec3 at) { aim = {me, glm::normalize(at - me), me}; }
    void walk(glm::vec3 to) { const float t = glm::distance(me, to) / 5; me = to; run(t); }
    ObjectId find(const char* name, glm::vec3 near) const {
        ObjectId best = kNoObject;
        for (ObjectId i = 0; i < p.objects().size(); ++i) { const Object& o = p.objects()[i]; if (o.alive && std::string(o.desc.name) == name && (best == kNoObject || glm::distance(o.curr.pos, near) < glm::distance(p.objects()[best].curr.pos, near))) best = i; }
        return best;
    }
    // Goes round the building and works on the part that is nearest, up to a height that can be reached from the ground.
    void labour(const char* name, Tool t, float each, float seconds, float top = 2.6f) {
        const int s = site(name);
        const glm::vec3 c = d.sites()[size_t(s)].centre;
        tool = t; held = t == Tool::Cutter;
        std::map<ObjectId, int> tries;
        me = {c.x, 1.65f, c.z + 6};
        while (w.time() < seconds && w.active()) {
            ObjectId best = kNoObject;
            float far = 1e9f;
            for (ObjectId i = 0; i < p.objects().size(); ++i) {
                const Object& o = p.objects()[i];
                if (!o.alive || !d.isStanding(i) || d.siteOf(i) != s || o.curr.pos.y - o.desc.size.y / 2 > top || o.curr.pos.y < 0.3f || tries[i] > 3) continue;
                const float f = glm::distance(glm::vec3(o.curr.pos.x, 1.65f, o.curr.pos.z), me) - 3 * d.load(i);
                if (f < far) { far = f; best = i; }
            }
            if (best == kNoObject) break;
            ++tries[best];
            glm::vec3 at = p.objects()[best].curr.pos;
            at.y = std::min(at.y, 2.2f);
            glm::vec3 out(at.x - c.x, 0, at.z - c.z);
            out = std::abs(out.x) > std::abs(out.z) ? glm::vec3(out.x > 0 ? 1 : -1, 0, 0) : glm::vec3(0, 0, out.z > 0 ? 1 : -1);
            walk({at.x + out.x * 2.2f, 1.65f, at.z + out.z * 2.2f});
            look(at);
            seen.acted = true;
            if (t == Tool::Hammer) b.press(t, aim);
            run(each);
        }
        held = false;
    }
    // Fetches things with the gravity gun and throws them at the building.
    void lob(const char* what, glm::vec3 from, glm::vec3 at, float lift, int times) {
        tool = Tool::Gravity;
        for (int i = 0; i < times && w.active(); ++i) {
            ObjectId o = find(what, from);
            for (ObjectId k = 0; k < p.objects().size(); ++k) {   // the nearest one with a clear view
                const Object& q = p.objects()[k];
                if (!q.alive || std::string(q.desc.name) != what) continue;
                const Aim a{{q.curr.pos.x, 1.65f, q.curr.pos.z + 5}, glm::normalize(q.curr.pos - glm::vec3(q.curr.pos.x, 1.65f, q.curr.pos.z + 5)), {q.curr.pos.x, 1.65f, q.curr.pos.z + 5}};
                const auto hit = g.look(a, 26);
                const bool ok = hit && hit->object == k;
                const auto best = o == kNoObject ? std::nullopt : g.look({{p.objects()[o].curr.pos.x, 1.65f, p.objects()[o].curr.pos.z + 5}, glm::normalize(p.objects()[o].curr.pos - glm::vec3(p.objects()[o].curr.pos.x, 1.65f, p.objects()[o].curr.pos.z + 5)), {p.objects()[o].curr.pos.x, 1.65f, p.objects()[o].curr.pos.z + 5}}, 26);
                if (ok && (!best || best->object != o || glm::distance(q.curr.pos, from) < glm::distance(p.objects()[o].curr.pos, from))) o = k;
            }
            if (o == kNoObject) return;
            const glm::vec3 q = p.objects()[o].curr.pos;
            walk({q.x, 1.65f, q.z + 5});
            look(q);
            seen.acted = true;
            if (!g.grab(aim, 0, true)) { std::printf("cannot pick up %s\n", what); continue; }
            look(q + glm::vec3(0, 4, 0));
            run(1);
            for (int k = 0; k < 20; ++k) { me = glm::mix(me, from, 0.15f); look(at + glm::vec3(0, lift, 0)); run(0.1f); }
            const ObjectId h = g.held();
            if (h == kNoObject) { std::printf("dropped\n"); continue; }
            g.throwObject(aim.dir);
            w.threw(h, me);
            run(2.5f);
        }
    }
    int finish(const char* what) {
        run(90);
        std::printf("  %-22s %s  %d parts, metres or %%, %d charges, %.0f s, %d stars %s\n", what, w.state() == Work::State::Won ? "won " : "lost", w.done(), w.used(), double(w.time()),
                    w.state() == Work::State::Won ? w.stars() : 0, w.why().c_str());
        std::fflush(stdout);
        return w.state() == Work::State::Won ? w.stars() : 0;
    }
};
}

// Every challenge can be done, and the stars can be had.
// How a building breaks hangs a little on luck, so the robot may try six times with other dice.
#define CHALLENGE(id) TEST_CASE("challenge " id) { const char* const what = id; const auto play = [&](Site& s, const Challenge& j, [[maybe_unused]] uint32_t dice)
#define STARS(n) ; int best = 0; for (uint32_t dice = 7; dice < 13 && best < n; ++dice) { Site s; const Challenge& j = s.find(what); s.begin(what); s.d.reseed(dice); play(s, j, dice); best = std::max(best, s.finish(j.id)); } CHECK(best >= n); }

static void mend(Site& s, std::initializer_list<const char*> names) {
    s.run(1);
    for (const char* n : names) {
        const int i = s.site(n);
        const auto& q = s.d.sites()[size_t(i)];
        CHECK(s.d.missing(i) > 20);
        s.seen.acted = true;
        s.walk({q.lo.x - 5, 1.65f, q.centre.z});
        s.tool = Tool::Repair;
        s.held = true;
        s.look({q.lo.x + 0.1f, 0.6f, q.centre.z});
        for (int k = 0; k < 300 && s.d.missing(i) && s.w.active(); ++k) s.run(0.25f);
    }
}
CHALLENGE("sixty") { for (const char* n : {"Shops", "Bank", "Corner shops"}) for (auto at : s.weak(n, 4, glm::vec3(0), 4)) { s.run(2); if (s.w.active()) s.blast(at); } } STARS(3)
CHALLENGE("single") { s.blast({62.8f, 1.2f, 4.0f}); } STARS(3)
CHALLENGE("arms") { s.labour("House 1", Tool::Hammer, 0.20f + 0.03f * float(dice), 60); } STARS(3)        // how well blind blows do hangs on luck: other rhythms earn 1 to 3 stars
CHALLENGE("throw") { s.lob("Car body", {198, 1.65f, 32}, {170, 1.65f, 32}, 24, 1); CHECK(s.w.thrown() > 10); } STARS(3)
CHALLENGE("rebuild") { mend(s, {"Factory"}); } STARS(3)

TEST_CASE("challenges are lost too, and start in a free spot") {
    { Site s; s.begin("single"); s.blast({250, 1, -20}, 0.1f); CHECK(s.finish("a wasted charge") == 0); CHECK(s.w.why() == "Not enough came down"); }
    { Site s; s.begin("rebuild"); s.seen.acted = true; s.run(95); CHECK(s.finish("no work done") == 0); CHECK(s.w.why() == "Out of time"); }
    Site s;
    s.run(1);
    for (const Challenge& c : challenges()) {
        CAPTURE(std::string(c.id));
        if (c.site) CHECK(s.site(c.site) >= 0);
        const auto down = s.p.raycast(c.from + glm::vec3(0, 2.2f, 0), {0, -1, 0}, 4);
        CHECK(down);
        if (down) CHECK(std::abs(down->point.y - c.from.y) < 0.35f);         // nothing stands on the spot
        for (glm::vec3 v : {glm::vec3(1, 0, 0), glm::vec3(-1, 0, 0), glm::vec3(0, 0, 1), glm::vec3(0, 0, -1)}) CHECK(!s.p.raycast(c.from + glm::vec3(0, 1, 0), v, 0.45f));
    }
}

TEST_CASE("stars, awards and saving") {
    Career c;
    const Challenge& a = challenges()[0];
    CHECK(!c.finish(a, 0).better);
    CHECK(c.finish(a, 1).better);
    CHECK(c.finish(a, 3, 510).better);
    CHECK(!c.finish(a, 2, 300).better);
    CHECK(c.stars() == 3);
    CHECK(c.best(a.id) == 3);
    CHECK(c.score(a.id) == 510);
    CHECK(c.grant("view"));
    CHECK(!c.grant("view"));
    CHECK(!c.grant("learn"));                                          // went with the research
    c.felled.insert("Old gatehouse");
    c.found.insert(4);
    Career d;
    d.read(c.write());
    CHECK(d.write() == c.write());
    d.read("nonsense 3 0\nchallenge first 99 1\nxyz\nchallenge\n");      // a damaged save does no harm
    CHECK(d.stars() == 0);
    // What was saved while there were jobs, money and research: the challenges, awards and gears stay.
    d.read("money 4200\njob first 3 0\njob sixty 2 260\nstudy hammer1\naward view\naward learn\ngear 7\nfelled Shops\n");
    CHECK(d.stars() == 2);
    CHECK(d.score("sixty") == 260);
    CHECK(d.has("view"));
    CHECK(!d.has("learn"));
    CHECK(d.found.count(7) == 1);
    CHECK(d.felled.count("Shops") == 1);
}
