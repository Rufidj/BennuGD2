import "libmod_gfx";
import "libmod_misc";
import "libmod_input";

GLOBAL int fotogramas;

PROCESS cuadro(double x, double y, int vx, int vy)
BEGIN
    graph = map_new(24, 24); map_clear(0, graph, rgb(rand(80, 255), rand(80, 255), rand(80, 255)));
    LOOP
        x += vx; y += vy;
        IF (x < 12 OR x > 628) vx = -vx; END
        IF (y < 12 OR y > 348) vy = -vy; END
        angle += 3000;
        FRAME;
    END
END

PROCESS main()
PRIVATE int i;
BEGIN
    set_mode(640, 360); set_fps(60, 0);
    write(0, 320, 20, 4, "BennuGD2 en el navegador");
    FOR (i = 0; i < 40; i++) cuadro(rand(20, 600), rand(20, 340), rand(1, 4), rand(1, 4)); END
    LOOP
        IF (key(_ESC)) exit(); END
        fotogramas++;
        FRAME;
    END
END
