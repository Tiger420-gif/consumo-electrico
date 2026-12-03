# Analisis de consumo electrico (Examen 3 - IE313 / EE463, 2026-2)

Nucleo de calculo en **C++** + interfaz grafica en **Python (Tkinter)**.

## Estructura
- `cpp/consumo_core.cpp` : nucleo C++ (energia por equipo, total, costo, potencia por intervalo, validacion).
- `python/consumo/datos.py` : clase `TablaPotencias` (carga y valida el CSV).
- `python/consumo/seleccion.py` : indexadores (lista, corte, mascara booleana, submatriz con `np.ix_`).
- `python/consumo/nucleo.py` : clase `NucleoCpp` (comunicacion con C++ por `subprocess`).
- `python/consumo/controlador.py` : clase `Analisis` (une datos, seleccion y nucleo; compara A y B).
- `python/consumo/gui.py` : interfaz Tkinter (cada boton es un evento).
- `python/consumo/exportar.py` : exporta resultados a CSV.
- `data/caso_verificacion.csv` : caso obligatorio del enunciado.
- `tests/test_verificacion.py` : pruebas automaticas.

## Dependencias
Python 3.10+ con Tkinter, `numpy` y `matplotlib` (`pip install -r requirements.txt`), y un compilador C++17 (g++).

## Compilar el nucleo C++
- Linux/macOS: `make`  (genera `build/consumo_core`)
- Windows (MinGW): `g++ -O2 -std=c++17 -o build/consumo_core.exe cpp/consumo_core.cpp`
- Otra ruta: variable de entorno `CONSUMO_CORE`.

## Ejecutar la aplicacion
`python python/main.py` -> "Cargar CSV" -> elegir dt, tarifa y seleccion -> "Ejecutar nucleo C++".

## Reproducir las verificaciones
`python -m unittest discover -s tests -v`

## Contrato de intercambio Python <-> C++
Python escribe un archivo temporal de texto y ejecuta `consumo_core <archivo>`. El nucleo responde JSON por stdout.

Entrada (indices desde cero implicitos; unidades: W, horas, COP/kWh):
```
DT,<horas>          finito y > 0
TARIFA,<COP/kWh>    finita y >= 0
FILAS,<m>           entero >= 1
COLUMNAS,<n>        entero >= 1
<m lineas de n potencias en W separadas por coma, finitas y >= 0>
```
Salida correcta (codigo 0):
`{"ok":true,"nucleo":"cpp","filas":m,"columnas":n,"energia_equipo_kwh":[...],"energia_total_kwh":x,"costo_cop":y,"potencia_intervalo_w":[...]}`

Error (codigo 2): `{"ok":false,"error":"mensaje"}` (tabla vacia o no rectangular, valor no numerico/NaN/inf/negativo, DT <= 0, tarifa < 0, numero de filas distinto del declarado).

## Orden de la mascara booleana
1) Se calcula la potencia total de cada fila sobre la matriz ORIGINAL con todas las columnas. 2) Se conservan las filas con total >= umbral. 3) Despues se eligen las columnas.
