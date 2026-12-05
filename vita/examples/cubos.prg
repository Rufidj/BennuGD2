// libmod_3d + Jolt en PS Vita: cubos que caen sobre un suelo, con cielo y sombras del sol.
import "libmod_gfx";
import "libmod_misc";
import "libmod_input";
import "libmod_3d";

GLOBAL
    int escena, cubo, mat[3];
    int cuadros, t0, fps;
    string texto;
END

PROCESS caja(double px, double py, double pz, int m)
PRIVATE int e, b;
BEGIN
    e = g3d_entity_spawn(escena, 0, px, py, pz);
    g3d_entity_set_mesh(e, cubo);
    g3d_entity_set_material(e, mat[m]);
    b = g3d_rigidbody_create(px, py, pz, 0.5, 0.5, 0.5, 1.0);
    LOOP
        g3d_entity_set_position(e, g3d_rigidbody_render_x(b), g3d_rigidbody_render_y(b), g3d_rigidbody_render_z(b));
        g3d_entity_set_rotation(e, g3d_rigidbody_angle_x(b), g3d_rigidbody_angle_y(b), g3d_rigidbody_angle_z(b));
        FRAME;
    END
END

PROCESS main()
PRIVATE int i, cam, suelo, e, sol, msuelo;
BEGIN
    set_mode(960, 544); set_fps(60, 0);
    cam = g3d_camera_create(); g3d_camera_set_active(cam);
    escena = g3d_scene_create("prueba"); g3d_scene_set_active(escena);
    g3d_camera_set_position(cam, 12.0, 9.0, 16.0); g3d_camera_look_at(cam, 0.0, 1.5, 0.0, 0.0, 1.0, 0.0);
    g3d_sky_enable(1);
    sol = g3d_light_create(0); g3d_light_set_direction(sol, -0.4, -0.8, -0.3); g3d_light_set_intensity(sol, 1.6);
    g3d_set_shadows(1);
    g3d_jolt_ground(0);
    cubo = g3d_primitive_cube();
    msuelo = g3d_material_create(); g3d_material_set_color(msuelo, 0.25, 0.45, 0.2, 1.0); g3d_material_set_roughness(msuelo, 0.9);
    suelo = g3d_entity_spawn(escena, 0, 0.0, -0.5, 0.0);
    g3d_entity_set_mesh(suelo, cubo); g3d_entity_set_material(suelo, msuelo); g3d_entity_set_scale(suelo, 40.0, 1.0, 40.0);
    g3d_rigidbody_create(0.0, -0.5, 0.0, 20.0, 0.5, 20.0, 0.0);
    IF (argc > 1)                                                  // pruebas: sinsombras | sinssao | sinbloom | sinibl
        IF (argv[1] == "sinsombras") g3d_set_shadows(0); END
        IF (argv[1] == "sinssao") g3d_set_ssao(0, 0.5, 1.2); END
        IF (argv[1] == "ssao") g3d_set_ssao(1, 0.5, 1.2); END
        IF (argv[1] == "sinibl") g3d_set_ibl(0, 1.0); END
    END
    FOR (i = 0; i < 3; i++) mat[i] = g3d_material_create(); g3d_material_set_roughness(mat[i], 0.5); END
    g3d_material_set_color(mat[0], 0.8, 0.1, 0.1, 1.0); g3d_material_set_color(mat[1], 0.1, 0.3, 0.8, 1.0); g3d_material_set_color(mat[2], 0.9, 0.7, 0.1, 1.0);
    FOR (i = 0; i < 60; i++) caja(rand(-30, 30) / 10.0, 2.0 + i * 0.7, rand(-30, 30) / 10.0, i % 3); END
    write(0, 480, 20, 4, "BennuGD2 Vita: libmod_3d + Jolt"); write_var(0, 480, 44, 4, texto);
    t0 = get_timer();
    LOOP
        IF (key(_ESC)) exit(); END
        g3d_rigidbody_step(1.0 / 60.0);
        cuadros++;
        IF (get_timer() - t0 >= 1000)
            fps = cuadros * 1000 / (get_timer() - t0); cuadros = 0; t0 = get_timer();
            texto = "fps " + fps; say(texto);
        END
        FRAME;
    END
END
