"""Pruebas automaticas (unittest). Ejecutar desde la raiz:  python -m unittest -v
Requiere haber compilado el nucleo C++ (make)."""
import os
import sys
import unittest

import numpy as np

RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
sys.path.insert(0, os.path.join(RAIZ, "python"))

from consumo.controlador import Analisis          # noqa: E402
from consumo.nucleo import NucleoCpp, NucleoError  # noqa: E402
from consumo.seleccion import SeleccionError       # noqa: E402


class PruebasExamen3(unittest.TestCase):
    def setUp(self):
        self.a = Analisis()
        self.a.cargar(os.path.join(RAIZ, "data", "caso_verificacion.csv"))
        self.a.dt, self.a.tarifa = 1.0, 800.0

    def todas(self):
        return self.a.seleccionar("lista", filas=[0, 1, 2, 3])

    def test_caso_obligatorio(self):
        r = self.a.ejecutar(self.todas())
        self.assertEqual(r.nucleo, "cpp")
        np.testing.assert_allclose(r.energia_equipo_kwh, [0.4, 0.6, 0.2])
        self.assertAlmostEqual(r.energia_total_kwh, 1.2)
        self.assertAlmostEqual(r.costo_cop, 960)
        np.testing.assert_allclose(r.potencia_intervalo_w, [300, 350, 400, 150])

    def test_filas_y_columnas(self):
        s = self.a.seleccionar("lista", columnas=[0, 2], filas=[0, 2])
        np.testing.assert_array_equal(s.submatriz, [[100, 0], [0, 100]])
        r = self.a.ejecutar(s)
        self.assertAlmostEqual(r.energia_total_kwh, 0.2)
        self.assertAlmostEqual(r.costo_cop, 160)

    def test_orden_conservado(self):
        s = self.a.seleccionar("lista", columnas=[2, 0], filas=[2, 0])
        np.testing.assert_array_equal(s.submatriz, [[100, 0], [0, 100]])
        self.assertEqual(s.filas, [2, 0])

    def test_corte(self):
        s = self.a.seleccionar("corte", inicio=0, fin=4, paso=2)
        self.assertEqual(s.filas, [0, 2])
        for malo in (dict(inicio=0, fin=9, paso=1), dict(inicio=3, fin=2, paso=1),
                     dict(inicio=0, fin=4, paso=0), dict(inicio=-1, fin=4, paso=1)):
            with self.assertRaises(SeleccionError):
                self.a.seleccionar("corte", **malo)

    def test_mascara_umbral_350(self):
        s = self.a.seleccionar("mascara", umbral=350)
        self.assertEqual(s.filas, [1, 2])
        r = self.a.ejecutar(s)
        self.assertAlmostEqual(r.energia_total_kwh, 0.75)
        self.assertAlmostEqual(r.costo_cop, 600)

    def test_mascara_primero_filtra_luego_columnas(self):
        # El filtro usa el total de la matriz ORIGINAL (todas las columnas)
        s = self.a.seleccionar("mascara", umbral=350, columnas=[0])
        self.assertEqual(s.filas, [1, 2])
        np.testing.assert_array_equal(s.submatriz, [[200], [0]])

    def test_comparacion(self):
        self.a.guardar("A", self.a.seleccionar("lista", columnas=[0, 2], filas=[0, 2]))
        self.a.guardar("B", self.a.seleccionar("mascara", umbral=350))
        c = self.a.comparar()
        self.assertEqual(c["A"]["filas"], [0, 2])
        self.assertEqual(c["B"]["filas"], [1, 2])
        self.assertAlmostEqual(c["diferencia_costo_cop"], 600 - 160)

    def test_un_solo_dato(self):
        s = self.a.seleccionar("lista", filas=[1], columnas=[0])
        r = self.a.ejecutar(s)
        self.assertAlmostEqual(r.energia_total_kwh, 0.2)
        self.assertAlmostEqual(r.costo_cop, 160)

    def test_seleccion_vacia(self):
        with self.assertRaises(SeleccionError):
            self.a.seleccionar("lista", filas=[])
        with self.assertRaises(SeleccionError):
            self.a.seleccionar("mascara", umbral=10_000)
        with self.assertRaises(SeleccionError):
            self.a.seleccionar("lista", filas=[0], columnas=[])
        with self.assertRaises(SeleccionError):
            self.a.seleccionar("lista", filas=[7])

    def test_entradas_invalidas_en_cpp(self):
        n = NucleoCpp()
        base = "DT,1\nTARIFA,800\nFILAS,2\nCOLUMNAS,2\n"
        casos = {
            "no rectangular": base + "1,2\n3\n",
            "texto": base + "1,abc\n3,4\n",
            "negativo": base + "1,-2\n3,4\n",
            "nan": base + "1,nan\n3,4\n",
            "inf": base + "1,inf\n3,4\n",
            "faltan filas": base + "1,2\n",
            "sobran filas": base + "1,2\n3,4\n5,6\n",
            "dt cero": "DT,0\nTARIFA,800\nFILAS,1\nCOLUMNAS,1\n5\n",
            "tarifa negativa": "DT,1\nTARIFA,-1\nFILAS,1\nCOLUMNAS,1\n5\n",
            "vacia": "",
        }
        for nombre, txt in casos.items():
            with self.subTest(nombre):
                with self.assertRaises(NucleoError):
                    n.calcular_texto(txt)


if __name__ == "__main__":
    unittest.main(verbosity=2)
