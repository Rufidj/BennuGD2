// Prueba 2D para PS Vita: cuadros que rebotan y el texto con los fps.
import "libmod_gfx";
import "libmod_misc";
import "libmod_input";

GLOBAL int cuadros; int t0; int fps; string texto = "fps ?";

PROCESS cuadro(double x, double y, int vx, int vy)
BEGIN
    graph = map_new(24, 24); map_clear(0, graph, rgb(rand(80, 255), rand(80, 255), rand(80, 255)));
    LOOP
        x += vx; y += vy;
        IF (x < 12 OR x > 948) vx = -vx; END
        IF (y < 12 OR y > 532) vy = -vy; END
        angle += 3000;
        FRAME;
    END
END

PROCESS main()
PRIVATE int i;
BEGIN
    set_mode(960, 544); set_fps(60, 0);
    write(0, 480, 20, 4, "BennuGD2 en PS Vita");
    write_var(0, 480, 44, 4, texto);
    FOR (i = 0; i < 60; i++) cuadro(rand(20, 940), rand(20, 520), rand(1, 4), rand(1, 4)); END
    say("hola: empieza");
    t0 = get_timer();
    LOOP
        IF (key(_ESC)) exit(); END
        cuadros++;
        IF (get_timer() - t0 >= 1000) fps = cuadros * 1000 / (get_timer() - t0); cuadros = 0; t0 = get_timer(); texto = "fps " + fps; say(texto); END
        FRAME;
    END
END
