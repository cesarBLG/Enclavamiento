"""Pruebas de la generación automática de pasos (directos y con desviada)."""

from pathlib import Path
import sys
import unittest


EDITOR_SRC = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(EDITOR_SRC))

from generar_rutas import generar_automaticas


def estacion(talones_a2=("X:CV1", "X:CV2")):
    """Estación de dos vías entre los bloqueos P (lado Par) y Q (lado Impar).

    La vía directa es CV1 si A2 tiene CV1 como talón 0.
    """
    señales = {
        "E1": {"Tipo": "Entrada", "Sección": "X:A1", "Pin": 0, "Lado": "Impar"},
        "E2": {"Tipo": "Entrada", "Sección": "X:A2", "Pin": 0, "Lado": "Par"},
        "S1/1": {"Tipo": "Salida", "Sección": "X:A2", "Pin": talones_a2.index("X:CV1"), "Lado": "Impar"},
        "S1/2": {"Tipo": "Salida", "Sección": "X:A2", "Pin": talones_a2.index("X:CV2"), "Lado": "Impar"},
        "S2/1": {"Tipo": "Salida", "Sección": "X:A1", "Pin": 0, "Lado": "Par"},
        "S2/2": {"Tipo": "Salida", "Sección": "X:A1", "Pin": 1, "Lado": "Par"},
    }
    return {
        "Secciones": {
            "CVB1": {"Conexiones": {"Par": [], "Impar": ["X:A1"]}},
            "A1": {"Tipo": "Aguja", "Lado": "Impar", "SecciónPunta": "X:CVB1",
                   "SeccionesTalón": ["X:CV1", "X:CV2"]},
            "CV1": {"Conexiones": {"Par": ["X:A1"], "Impar": ["X:A2"]}},
            "CV2": {"Conexiones": {"Par": ["X:A1"], "Impar": ["X:A2"]}},
            "A2": {"Tipo": "Aguja", "Lado": "Par", "SecciónPunta": "X:CVB2",
                   "SeccionesTalón": list(talones_a2)},
            "CVB2": {"Conexiones": {"Par": ["X:A2"], "Impar": []}},
        },
        "Señales": señales,
        "Bloqueos": [
            {"Colateral": "P", "Lado": "Par", "CVs": ["X:CVB1"], "Tipo": "BAU"},
            {"Colateral": "Q", "Lado": "Impar", "CVs": ["X:CVB2"], "Tipo": "BAU"},
        ],
        "DestinosRuta": {ident: {} for ident in [*señales, "P", "Q"]},
    }


def tres_escapes(con_salida=False):
    """Dos vías paralelas unidas por tres escapes consecutivos.

    La Entrada E1 está en la vía 1 y el bloqueo Q en la vía 2: todo paso
    E1→Q atraviesa un escape (dos agujas a desviada). Con con_salida, la vía
    2 tiene tras los escapes un estacionamiento CV2d y una Salida S1 en L2d.
    """
    secciones = {
        "CVB1": {"Conexiones": {"Par": [], "Impar": ["X:L1a"]}},
        "L1a": {"Conexiones": {"Par": ["X:CVB1"], "Impar": ["X:X1a"]}},
        "L1d": {"Conexiones": {"Par": ["X:X3a"], "Impar": []}},
        "L2a": {"Conexiones": {"Par": [], "Impar": ["X:X1b"]}},
        "L2d": {"Conexiones": {"Par": ["X:X3b"], "Impar": ["X:CVB2"]}},
        "CVB2": {"Conexiones": {"Par": ["X:L2d"], "Impar": []}},
    }
    vía1 = ["X:L1a", "X:X1a", "X:X2a", "X:X3a", "X:L1d"]
    vía2 = ["X:L2a", "X:X1b", "X:X2b", "X:X3b", "X:L2d"]
    for k in range(1, 4):
        secciones[f"X{k}a"] = {"Tipo": "Aguja", "Lado": "Impar", "SecciónPunta": vía1[k - 1],
                               "SeccionesTalón": [vía1[k + 1], f"X:X{k}b"]}
        secciones[f"X{k}b"] = {"Tipo": "Aguja", "Lado": "Par", "SecciónPunta": vía2[k + 1],
                               "SeccionesTalón": [vía2[k - 1], f"X:X{k}a"]}
    señales = {
        "E1": {"Tipo": "Entrada", "Sección": "X:L1a", "Pin": 0, "Lado": "Impar"},
        "E2": {"Tipo": "Entrada", "Sección": "X:L2d", "Pin": 0, "Lado": "Par"},
    }
    destinos = {"P": {}, "Q": {}}
    if con_salida:
        secciones["X3b"]["SecciónPunta"] = "X:CV2d"
        secciones["CV2d"] = {"Conexiones": {"Par": ["X:X3b"], "Impar": ["X:L2d"]},
                             "Estacionamiento": True}
        secciones["L2d"]["Conexiones"]["Par"] = ["X:CV2d"]
        señales["S1"] = {"Tipo": "Salida", "Sección": "X:L2d", "Pin": 0, "Lado": "Impar"}
        destinos["S1"] = {}
    return {
        "Secciones": secciones,
        "Señales": señales,
        "Bloqueos": [
            {"Colateral": "P", "Lado": "Par", "CVs": ["X:CVB1"], "Tipo": "BAU"},
            {"Colateral": "Q", "Lado": "Impar", "CVs": ["X:CVB2"], "Tipo": "BAU"},
        ],
        "DestinosRuta": destinos,
    }


def pasos_directos(dependencia):
    rutas = generar_automaticas("X", dependencia)
    return [
        ruta for ruta in rutas
        if ruta["Tipo"] == "Itinerario" and ruta["Inicio"] in ("E1", "E2")
        and ruta.get("Bloqueo")
    ]


class PasoDirectoTest(unittest.TestCase):
    def test_genera_pasos_directos_en_ambos_sentidos(self):
        rutas = {(r["Inicio"], r["Destino"]): r for r in pasos_directos(estacion())}
        self.assertEqual(set(rutas), {("E1", "Q"), ("E2", "P")})
        self.assertEqual(rutas["E1", "Q"]["SecciónFin"], "A2")
        self.assertEqual(rutas["E1", "Q"]["Bloqueo"], "Q")
        self.assertEqual(rutas["E1", "Q"]["PosiciónAparatos"], {"A1": [0, 0], "A2": [0, 0]})
        self.assertEqual(rutas["E2", "P"]["SecciónFin"], "A1")
        self.assertEqual(rutas["E2", "P"]["PosiciónAparatos"], {"A1": [0, 0], "A2": [0, 0]})

    def test_paso_directo_sin_alternativos(self):
        # La vía desviada (CV2) no se genera: el paso directo tiene menos agujas a desviada.
        rutas = pasos_directos(estacion())
        self.assertTrue(all("Alternativo" not in ruta for ruta in rutas))
        self.assertEqual(len(rutas), 2)

    def test_sin_via_directa_dos_pasos_con_una_desviada(self):
        # CV1 entra en A2 por el talón 1: no existe un camino con todo a pin 0,
        # y por CV1 y por CV2 hay una sola aguja a desviada.
        rutas = [r for r in pasos_directos(estacion(talones_a2=("X:CV2", "X:CV1"))) if r["Inicio"] == "E1"]
        self.assertEqual([r.get("Alternativo") for r in rutas], [None, 0])
        self.assertEqual(rutas[0]["PosiciónAparatos"], {"A1": [0, 0], "A2": [1, 0]})
        self.assertEqual(rutas[1]["PosiciónAparatos"], {"A1": [0, 1], "A2": [0, 0]})
        self.assertTrue(all(r["Destino"] == "Q" and r["SecciónFin"] == "A2" for r in rutas))

    def test_tres_pasos_equivalentes_numera_alternativos(self):
        rutas = [r for r in pasos_directos(tres_escapes()) if r["Inicio"] == "E1"]
        self.assertEqual([r.get("Alternativo") for r in rutas], [None, 1, 2])
        for ruta in rutas:
            self.assertEqual(ruta["Destino"], "Q")
            self.assertEqual(ruta["SecciónFin"], "L2d")
            desviadas = [a for a, pines in ruta["PosiciónAparatos"].items() if pines != [0, 0]]
            self.assertEqual(len(desviadas), 2)
        # A igual longitud se prefiere seguir por directa cuanto antes: el
        # primero cruza por el último escape y el último por el primero.
        self.assertEqual(rutas[0]["PosiciónAparatos"]["X3a"], [0, 1])
        self.assertEqual(rutas[2]["PosiciónAparatos"]["X1a"], [0, 1])



class AlternativosEntreSeñalesTest(unittest.TestCase):
    def test_rutas_entre_señales_numeran_alternativos(self):
        rutas = generar_automaticas("X", tres_escapes(con_salida=True))
        for tipo in ("Itinerario", "Maniobra", "Rebase"):
            with self.subTest(tipo=tipo):
                hacia_s1 = [r for r in rutas if r["Inicio"] == "E1" and r["Destino"] == "S1" and r["Tipo"] == tipo]
                self.assertEqual([r.get("Alternativo") for r in hacia_s1], [None, 1, 2])
                self.assertTrue(all(r["SecciónFin"] == "CV2d" for r in hacia_s1))
                self.assertEqual(hacia_s1[0]["PosiciónAparatos"]["X3a"], [0, 1])
                self.assertEqual(hacia_s1[2]["PosiciónAparatos"]["X1a"], [0, 1])

    def test_un_solo_camino_sin_alternativo(self):
        rutas = generar_automaticas("X", estacion())
        entre_señales = [r for r in rutas if not r.get("Bloqueo")]
        self.assertTrue(entre_señales)
        self.assertTrue(all("Alternativo" not in r for r in entre_señales))


if __name__ == "__main__":
    unittest.main()
