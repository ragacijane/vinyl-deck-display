/**
 * frame_pair.h - dve slike u PSRAM-u: jedna se prikazuje, druga se dopunjava
 *
 * Gotovi delovi iz LVGL-a idu u skrivenu sliku, a ekran prelazi na nju tek kad
 * je cela gotova. Posle zamene u staru sliku se prepisu samo delovi koji su se
 * poslednji put promenili.
 */
#pragma once
#include <stdint.h>
#include <string.h>

class FramePair {
public:
    void init(uint16_t * shown, uint16_t * hidden, int width)
    {
        _front = shown;
        _back = hidden;
        _w = width;
    }

    /* izmedju dva kadra, kad ekran vise ne cita staru sliku */
    void sync(void)
    {
        for(int i = 0; i < _count; i++) {
            const Rect & r = _dirty[i];
            for(int y = r.y1; y <= r.y2; y++)
                memcpy(_back + y * _w + r.x1, _front + y * _w + r.x1, (r.x2 - r.x1 + 1) * 2);
        }
        _count = 0;
    }

    bool stale(void) const { return _count > 0; }

    void write(int x1, int y1, int x2, int y2, const uint16_t * src)
    {
        const int w = x2 - x1 + 1;
        for(int y = y1; y <= y2; y++, src += w) memcpy(_back + y * _w + x1, src, w * 2);
        remember({ x1, y1, x2, y2 });
    }

    /* zameni slike; vraca onu koju ekran treba da prikaze */
    uint16_t * swap(void)
    {
        uint16_t * done = _back;
        _back = _front;
        _front = done;
        return done;
    }

private:
    struct Rect { int x1, y1, x2, y2; };
    static constexpr int MAX = 32;

    void remember(const Rect & r)
    {
        if(_count > 0) {
            Rect & p = _dirty[_count - 1];
            if(p.x1 == r.x1 && p.x2 == r.x2 && p.y2 + 1 == r.y1) { p.y2 = r.y2; return; }   /* nastavak */
        }
        if(_count < MAX) { _dirty[_count++] = r; return; }
        Rect & p = _dirty[MAX - 1];     /* nema mesta: prosiri poslednji */
        if(r.x1 < p.x1) p.x1 = r.x1;
        if(r.y1 < p.y1) p.y1 = r.y1;
        if(r.x2 > p.x2) p.x2 = r.x2;
        if(r.y2 > p.y2) p.y2 = r.y2;
    }

    uint16_t * _front = nullptr, * _back = nullptr;
    int _w = 0, _count = 0;
    Rect _dirty[MAX];
};
