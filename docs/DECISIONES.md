# Decisiones

## Respuestas de Alejo (25/12/2026)

- Entrada: expresión completa y teclas, con el resultado en vivo.
- Organización: modos separados; abre en la simple.
- La 1.0 incluye monedas, gráficas, ecuaciones y matrices, finanzas y fechas.
- Estilo: sobrio y nativo, personalizable con aspectos más interesantes, como el de un objeto físico real.
- Linux ahora (todas las distros posibles), Windows después.
- Recuerda el historial y el último modo.
- Números según el sistema, con ajuste.
- Licencia GPL: GPL-3.0-or-later.

## Interfaz: Qt Widgets

Ventana con un campo y 40 botones; Ryzen de 16 hilos limitado a 2, sesión KWin virtual, mediana de 5 arranques, 25/12/2026:

| Opción | Primer dibujo | RSS | Memoria privada |
|---|---|---|---|
| Qt Widgets | 48 ms | 64 MB | 12 MB |
| Qt Quick (GPU) | 188 ms | 170 MB | 43 MB |
| Qt Quick (software) | 81 ms | 79 MB | 17 MB |
| GTK 4 + libadwaita | 303 ms | 183 MB | 77 MB |

Qt Widgets gana en todo, funciona desde Qt 6.2 (Ubuntu 22.04) y sirve para Windows. Los aspectos se dibujan con QPainter.

## Motor: libqalculate 5.13.2, enlazado estático

- GPL-2.0-or-later, compatible con GPL-3. Unos 8 MB. Racionales exactos, y MPFR con aritmética de intervalos para el resto.
- Estático porque Ubuntu 22.04 trae la 3.22 y Debian 13 la 5.5: así todas las distros calculan igual. Sin curl, ICU ni órdenes externas.
- Descartados: SymEngine y GiNaC (sin intervalos ni formato para personas), mpdecimal (decimal, pero 1/3×3 no da 1), KCalc (motor no separable).
- **Trampa encontrada:** con el sistema en español, qalc entiende `0.1+0.2` como 3, porque el punto separa miles. Por eso Kalky no le pasa nunca lo escrito: tiene su propio analizador, que decide la precedencia, rechaza lo que no conoce y le entrega una expresión con todos los paréntesis y formato fijo.

## Otras

- Porcentaje de calculadora: `50+10%` es 55; `50×10%` es 5.
- `-2^2` es −4 y `2^3^2` es 512, como en matemáticas.
- Monedas: open.er-api.com (más de 160, incluidas las latinoamericanas que el BCE no publica; pide atribución). Solo se consulta al abrir Monedas y se guarda la última respuesta.
- La numeración trabaja con enteros de 8 a 64 bits con desbordamiento, como un procesador.
- Un solo .deb y un solo .rpm, compilados en Ubuntu 22.04 con el Qt de la distro.
- El paquete de Arch sale del .deb (`build-arch.sh`), con el motor incluido: con la libqalculate de Arch dejaría de abrir cada vez que la actualicen. El PKGBUILD sigue ahí para quien prefiera compilar.
- Sin teclas de memoria (M+, MR): el historial y `Ans` hacen lo mismo y se ven.
- Las gráficas usan siempre radianes. Las ecuaciones muestran solo soluciones reales, y cada una se comprueba sustituyéndola; si la búsqueda es numérica, Kalky avisa de que puede haber más.
- Los cuartiles son inclusivos, como `QUARTILE.INC` en las hojas de cálculo.
- Una conversión de moneda muestra 7 cifras como mucho, porque las tasas traen unas seis.
- Al reutilizar un resultado del historial tras cambiar de grados a radianes, se escriben sus cifras y no la expresión, que ahora daría otro número.
- Las celdas con fracciones son exactas en matrices y sistemas. Con raíces o π, lo que queda 40 cifras por debajo de las celdas cuenta como cero.
- En ecuaciones periódicas se busca en dos vueltas a cada lado; con restos o redondeos, entre −20 y 20. Kalky avisa de que puede haber más.
- Un trabajo nuevo cancela el anterior de la misma página, para que un cálculo lento no haga esperar.
- La barra de título es propia, como en las otras apps de Alejo: la fila del modo, el historial y el menú hace también de barra, para no gastar otra línea. Por eso el ancho mínimo es de 390 px y el inicial de 430: así ningún nombre de modo se corta en ningún idioma.
- El cursor de texto no parpadea: con el campo activo, el parpadeo gastaba 1 o 2 centésimas de segundo de CPU cada 10 s en reposo. Fijo, gasta 0.

## Paquetes

- El .deb y el .rpm usan el Qt del sistema (6.2 o posterior). El AppImage lleva Qt 6.12.1 con ICU reducido, OpenSSL y `libOpenGL`, que Ubuntu, Debian y Fedora no siempre traen.
- Desde Qt 6.4, Debian y Ubuntu separan el complemento de X11: la dependencia es `libqt6gui6 (>= 6.4) | qt6-qpa-plugins`.

## Medidas de la 1.1.0

Sesión Wayland virtual en el Ryzen de Alejo, sin límite de hilos, con `tests/startup.py`, 25/12/2026. Falta medir en el portátil con Athlon 3050U.

| | Primer dibujo | Memoria privada | CPU en 10 s de reposo |
|---|---|---|---|
| Paquete de Arch | 78 ms | 18 MB | 0 |
| AppImage | 116 ms | 36 MB | 0 |

## Rendimiento (26/12/2026)

`tests/bench.cpp` mide las acciones pesadas, `tests/load.py` prepara un HOME de prueba y `tests/sampler.c` con `tests/flame.py` sacan gráficos de llamas sin `perf`. Nada de eso va en los paquetes.

- Gráficas: cada curva se simplifica a los tramos rectos que se ven igual (0,04 píxeles) y se pinta en franjas de 128 píxeles. Qt recorre todos los cruces de cada fila al rellenar un trazo, así que una curva ancha entera sale mucho más cara que sus franjas. Las franjas dan exactamente los mismos píxeles.
- El icono de la ventana es el que lleva Kalky dentro. Buscarlo en el tema del sistema costaba una décima parte del arranque.
- Descartado: cargar libqalculate al abrir. El primer resultado bajaba de 24 a 0,4 ms, que no se nota, y tener Kalky solo abierto gastaba 5 MB más.
- Descartado: cargar solo parte de las definiciones de libqalculate. Ahorraba menos de 20 ms una vez, a cambio de poder estropear un resultado.
- La AppImage no lleva complementos de imágenes, 3D, estado de la red ni marcos de ventana, ni las bibliotecas que solo ellos pedían.
