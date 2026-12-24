#pragma once

// DDJ-1000BOX (24 dec.) : garde le DDJ-1000 en mode rekordbox.
// Sans ce mode, le DDJ remet SES effets par-dessus les notres (matin du 24 decembre : il avait
// decroche pendant l'ouverture de Mixxx). Quand il a decroche, le DDJ l'annonce sans arret
// (message 0x11) : on refait alors la connexion tout de suite, sans rien fermer.
// Tant qu'il n'annonce rien, cette classe n'envoie rien. Le mapping envoie le keepalive.
// C++ pur : teste dans mondjmoteur_test.cpp avec un faux DDJ.

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace mondj {

class RekordboxLink {
  public:
    using Bytes = std::vector<std::uint8_t>;

    // Un SysEx complet (F0 ... F7) recu du DDJ. Rend les messages a lui envoyer.
    std::vector<Bytes> feed(const std::uint8_t* pData,
            std::size_t size,
            std::int64_t nowMs,
            const std::array<std::uint8_t, 8>& random) {
        std::vector<Bytes> out;
        const Bytes& head = header();
        if (size < head.size() + 3 || pData[size - 1] != 0xF7) {
            return out;
        }
        for (std::size_t i = 0; i < head.size(); ++i) {
            if (pData[i] != head[i]) {
                return out;
            }
        }
        const Bytes body(pData + head.size(), pData + size - 1);
        const int step = body[0];
        if (step == 0x11) {
            // une annonce isolee ne compte pas : il en faut deux en 5 secondes
            const bool again = m_lastAnnounce >= 0 && nowMs - m_lastAnnounce < 5000;
            m_lastAnnounce = nowMs;
            if (again && (m_helloAt < 0 || nowMs - m_helloAt > 1000)) {
                m_helloAt = nowMs;
                m_step = 1;
                m_seed.assign(random.begin(), random.end());
                Bytes args;
                add(&args, 0x01, text("PioneerDJ"));
                add(&args, 0x02, text("rekordbox"));
                add(&args, 0x03, spread(m_seed));
                out.push_back(message(0x12, args));
            }
        } else if (step == 0x13 && m_step == 1) {
            auto args = parse(body);
            const Bytes seedDdj = join(args[0x03]);
            if (seedDdj.size() < 4) {
                return out;
            }
            const std::uint32_t first = (std::uint32_t(seedDdj[0]) << 24) |
                    (std::uint32_t(seedDdj[1]) << 16) | (std::uint32_t(seedDdj[2]) << 8) | seedDdj[3];
            const Bytes secret = u32(first ^ 0x680131FBu);
            if (join(args[0x04]) != u32(hash(m_seed, secret))) {
                m_step = 0; // reponse inattendue : on reessaiera a la prochaine annonce
                return out;
            }
            m_step = 2;
            Bytes reply;
            add(&reply, 0x01, text("PioneerDJ"));
            add(&reply, 0x02, text("rekordbox"));
            add(&reply, 0x04, spread(u32(hash(seedDdj, secret))));
            add(&reply, 0x05, spread({0x87, 0xA0, 0x8E, 0xEA, 0xC0, 0x90, 0x34, 0x76, 0x0B, 0x90}));
            out.push_back(message(0x14, reply));
        } else if (step == 0x15 && m_step == 2) {
            m_step = 0;
            m_lastAnnounce = -1;
            m_connected = true;
            out.push_back(raw({0x50, 0x01})); // keepalive ; les reglages suivent, par le mapping
        }
        return out;
    }

    // true une seule fois apres chaque connexion refaite
    bool takeConnected() {
        const bool connected = m_connected;
        m_connected = false;
        return connected;
    }

    static const Bytes& header() {
        static const Bytes kHeader{0xF0, 0x00, 0x40, 0x05, 0x00, 0x00, 0x02, 0x00, 0x00};
        return kHeader;
    }
    static std::uint32_t hash(const Bytes& a, const Bytes& b) {
        std::uint32_t h = 0x811C9DC5u;
        for (const Bytes* pPart : {&a, &b}) {
            for (std::uint8_t o : *pPart) {
                h = (h ^ o) * 0x01000193u;
            }
        }
        return h;
    }
    static Bytes u32(std::uint32_t n) {
        return {std::uint8_t(n >> 24), std::uint8_t(n >> 16), std::uint8_t(n >> 8), std::uint8_t(n)};
    }
    static Bytes spread(const Bytes& in) {
        Bytes out;
        for (std::uint8_t o : in) {
            out.push_back(o >> 4);
            out.push_back(o & 0x0F);
        }
        return out;
    }
    static Bytes join(const Bytes& in) {
        Bytes out;
        for (std::size_t i = 0; i + 1 < in.size(); i += 2) {
            out.push_back(static_cast<std::uint8_t>((in[i] << 4) | in[i + 1]));
        }
        return out;
    }
    static void add(Bytes* pArgs, std::uint8_t tag, const Bytes& value) {
        pArgs->push_back(tag);
        pArgs->push_back(static_cast<std::uint8_t>(value.size() + 2));
        pArgs->insert(pArgs->end(), value.begin(), value.end());
    }
    static Bytes raw(const Bytes& body) {
        Bytes out = header();
        out.insert(out.end(), body.begin(), body.end());
        out.push_back(0xF7);
        return out;
    }
    static Bytes message(std::uint8_t step, const Bytes& args) {
        Bytes body;
        add(&body, step, args);
        return raw(body);
    }
    static std::map<int, Bytes> parse(const Bytes& body) {
        std::map<int, Bytes> args;
        std::size_t i = 2;
        while (body.size() > 1 && i < body[1] && i + 1 < body.size()) {
            const std::size_t length = body[i + 1];
            if (length < 2 || i + length > body.size()) {
                break;
            }
            args[body[i]] = Bytes(body.begin() + static_cast<std::ptrdiff_t>(i + 2),
                    body.begin() + static_cast<std::ptrdiff_t>(i + length));
            i += length;
        }
        return args;
    }

  private:
    static Bytes text(const char* pText) {
        Bytes out;
        while (*pText) {
            out.push_back(static_cast<std::uint8_t>(*pText++));
        }
        return out;
    }

    int m_step = 0;
    std::int64_t m_lastAnnounce = -1;
    std::int64_t m_helloAt = -1;
    Bytes m_seed;
    bool m_connected = false;
};

} // namespace mondj
