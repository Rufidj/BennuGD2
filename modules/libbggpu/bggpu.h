/*
 * bggpu.h - capa grafica de BennuGD2
 *
 * BennuGD dibuja solo con la API de SDL_gpu. Esta libreria decide que hay debajo de SDL_gpu (OpenGL con sus renderers de
 * siempre, o Vulkan con un renderer propio de SDL_gpu sobre el RHI) y responde a lo poco que SDL_gpu no expone. Asi el motor
 * no tiene "if vulkan" ni llamadas gl*: todo lo que depende de la API grafica vive aqui.
 *
 * Eleccion del backend: variable de entorno BGD_BACKEND=vulkan|opengl (G3D_BACKEND es el nombre antiguo). Si el elegido no
 * puede arrancar, SDL_gpu sigue con el siguiente de su lista (Vulkan -> OpenGL).
 */
#ifndef __BGGPU_H
#define __BGGPU_H

#ifdef __cplusplus
extern "C" {
#endif

/* Antes de GPU_Init: registra en SDL_gpu los renderers de esta capa y fija su orden segun el backend pedido. */
void bggpu_register_renderers( void );

/* Tras GPU_Init: lado maximo de textura del renderer que arranco (0 si no se sabe). */
int bggpu_max_texture_size( void );

/* Sincronia vertical: 1 = si, 0 = no, -1 = adaptativa si la hay (si no, si). */
void bggpu_set_vsync( int mode );

#ifdef __cplusplus
}
#endif

#endif
