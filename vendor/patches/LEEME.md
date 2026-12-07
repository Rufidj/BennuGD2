# Parches locales de submódulos

`vendor/sdl-gpu` y `vendor/theoraplay` son repos de SplinterGU: los cambios locales no se pueden subir allí, así que se guardan aquí.

Aplicar tras clonar o actualizar los submódulos:

```
git -C vendor/sdl-gpu apply ../patches/sdl-gpu-local.patch
git -C vendor/theoraplay apply ../patches/theoraplay-local.patch
```

- sdl-gpu: contexto GL 3.3 de PS5 (USE_REAL_PS5_OPENGL), ajustes de PS Vita y de los renderers GL.
