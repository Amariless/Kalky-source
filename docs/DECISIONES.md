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
