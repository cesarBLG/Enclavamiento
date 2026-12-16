"""Cálculo automático de bañeras sobre la configuración del enclavamiento.

Hay bañera cuando, desde una señal de entrada, el tren se desvía a la
entrada y a la salida de la estación para volver a la misma vía por la que
habría circulado con todas las agujas a directa.

Para cada señal de entrada:

1. Se trazan todas las rutas hasta la siguiente señal absoluta (se
   atraviesan las pantallas virtuales y las señales de retroceso y de maniobra).
2. Desde la señal a la que llega la ruta con todas las agujas a directa
   (pin 0), se anotan las secciones que se recorren a directa hasta otra
   señal absoluta o una sección de trayecto.
3. Desde cada señal a la que llega el resto de rutas, se trazan todas las
   rutas posibles: si alcanzan una sección de la lista anterior hay
   bañera, y se guardan las posiciones de los aparatos necesarias para
   llegar; si alcanzan una señal absoluta o el trayecto, no la hay.

El resultado se escribe en la señal de entrada como::

    "Bañeras": {
        "<señal a la que llega la ruta a desviada>": [
            [{"Sección": "A2", "Lado": "Par", "Pines": {"Impar": 1, "Par": 0}}, ...],
            ...
        ]
    }

Cada elemento es un aparato recorrido hacia ``Lado``; ``Pines[Lado]`` es el
pin de salida y ``Pines[opuesto]`` el de entrada, como ``lados<int>`` en el
enclavamiento. Hay bañera si todos los aparatos de alguna de las listas
están en esa posición.

Trabaja sobre los diccionarios JSON de las dependencias, de modo que lo
usan tanto el editor (export.py) como tdb2ence.
"""

try:
    from topology import connections_by_side, normalize_connection
except ImportError:
    from editor.src.topology import connections_by_side, normalize_connection


OPUESTO = {"Par": "Impar", "Impar": "Par"}
# Señales que no terminan la ruta: se atraviesan.
TIPOS_ATRAVESADOS = ("Retroceso", "Maniobra")
CLASES_ATRAVESADAS = ("Virtual",)
# Señales que no están al inicio de una sección (no limitan rutas).
CLASES_IGNORADAS = ("Avanzada", "Indicadora")


def calcular_bañeras(dependencias, max_secciones=60):
    """Añade ``Bañeras`` a cada señal de entrada de ``dependencias`` (dep -> config).

    Las señales sin bañeras pierden la clave ``Bañeras`` si la tenían.
    """
    conexiones = {}

    def seccion(clave):
        return dependencias[clave[0]]["Secciones"][clave[1]]

    def lados_seccion(clave):
        if clave not in conexiones:
            conexiones[clave] = connections_by_side(seccion(clave), clave[0])
        return conexiones[clave]

    def existe(clave):
        return clave[1] in ((dependencias.get(clave[0]) or {}).get("Secciones") or {})

    def resolver(dep, ref, lado):
        """(clave de sección, lado en esa sección) de una referencia, o None."""
        conexion = normalize_connection(ref, dep)
        if conexion is None:
            return None
        clave = tuple(conexion["Id"].split(":", 1))
        if not existe(clave):
            return None
        return clave, (OPUESTO[lado] if conexion["InvertirParidad"] else lado)

    def referencia(clave, dep):
        return clave[1] if clave[0] == dep else f"{clave[0]}:{clave[1]}"

    # Secciones de trayecto: con bloqueo asociado, Trayecto, o CV de un bloqueo.
    trayecto = set()
    for dep, datos in dependencias.items():
        for b in datos.get("Bloqueos") or []:
            for ref in b.get("CVs") or []:
                r = resolver(dep, ref, "Par")
                if r is not None:
                    trayecto.add(r[0])

    def es_trayecto(clave):
        js = seccion(clave)
        return clave in trayecto or js.get("Trayecto", "Bloqueo" in js)

    # Señales al inicio de sección: (sección, pin de entrada, lado) -> (dep, id).
    indice = {}
    for dep, datos in dependencias.items():
        for sid, s in (datos.get("Señales") or {}).items():
            if s.get("Clase") in CLASES_IGNORADAS or s.get("Lado") not in OPUESTO:
                continue
            r = resolver(dep, s.get("Sección"), s["Lado"])
            if r is not None:
                indice[(r[0], s.get("Pin", 0), r[1])] = (dep, sid)

    def señal(ref):
        return dependencias[ref[0]]["Señales"][ref[1]]

    def es_absoluta(ref):
        s = señal(ref)
        clase = "Virtual" if s.get("ERTMS") else s.get("Clase")
        return s.get("Tipo") not in TIPOS_ATRAVESADOS and clase not in CLASES_ATRAVESADAS

    def avances(clave, pin, lado):
        """(pin de salida, (sección, pin de entrada, lado) siguiente o None) al recorrer ``lado``."""
        conex = lados_seccion(clave)
        salidas, entradas = conex[lado], conex[OPUESTO[lado]]
        if len(salidas) <= 1:
            pines = [0] if salidas else []
        elif len(entradas) <= 1:
            pines = range(len(salidas))  # aguja desde la punta
        else:
            pines = [pin] if pin < len(salidas) else []  # cruzamiento
        out = []
        for p in pines:
            c = salidas[p]
            sig = None
            if c is not None:
                r = resolver(clave[0], c, lado)
                if r is not None:
                    clave2, lado2 = r
                    for p2, c2 in enumerate(lados_seccion(clave2)[OPUESTO[lado2]]):
                        if c2 is not None and tuple(c2["Id"].split(":", 1)) == clave:
                            sig = (clave2, p2, lado2)
                            break
            out.append((p, sig))
        return out

    def es_aparato(clave):
        return seccion(clave).get("Tipo") == "Aguja"

    def elemento(clave, lado, pin_in, pin_out):
        return (clave, lado, pin_in, pin_out)

    def rutas_hasta_señal(clave, pin, lado):
        """Rutas desde la entrada de ``clave`` hasta la siguiente señal absoluta.

        Devuelve (señal, aparatos) con los aparatos recorridos.
        """
        out = []

        def visitar(clave, pin, lado, aparatos, vistos, primera):
            if not primera:
                s = indice.get((clave, pin, lado))
                if s is not None and es_absoluta(s):
                    out.append((s, aparatos))
                    return
                if es_trayecto(clave):
                    return
            if (clave, lado) in vistos or len(vistos) > max_secciones:
                return
            vistos = vistos | {(clave, lado)}
            for p, sig in avances(clave, pin, lado):
                ap = aparatos + [elemento(clave, lado, pin, p)] if es_aparato(clave) else aparatos
                if sig is not None:
                    visitar(*sig, ap, vistos, False)

        visitar(clave, pin, lado, [], frozenset(), True)
        return out

    def directa(aparatos):
        return all(pin_in == 0 and pin_out == 0 for _, _, pin_in, pin_out in aparatos)

    def secciones_directa(clave, pin, lado):
        """(sección, lado) recorridas a directa hasta señal absoluta o trayecto."""
        lista = set()
        primera = True
        while clave is not None and (clave, lado) not in lista and len(lista) <= max_secciones:
            if not primera:
                s = indice.get((clave, pin, lado))
                if s is not None and es_absoluta(s):
                    break
            if es_trayecto(clave):
                break
            primera = False
            lista.add((clave, lado))
            sig = dict(avances(clave, pin, lado)).get(0)
            if sig is None:
                break
            clave, pin, lado = sig
        return lista

    def rutas_bañera(clave, pin, lado, lista):
        """Posiciones de aparatos con las que se llega desde ``clave`` a una sección de ``lista``."""
        out = []

        def visitar(clave, pin, lado, aparatos, vistos, primera):
            if not primera:
                s = indice.get((clave, pin, lado))
                if s is not None and es_absoluta(s):
                    return
            if (clave, lado) in lista:
                # Aparato talonado: su posición también es necesaria para llegar.
                if es_aparato(clave) and len(lados_seccion(clave)[lado]) == 1:
                    aparatos = aparatos + [elemento(clave, lado, pin, 0)]
                out.append(aparatos)
                return
            if es_trayecto(clave) or (clave, lado) in vistos or len(vistos) > max_secciones:
                return
            vistos = vistos | {(clave, lado)}
            for p, sig in avances(clave, pin, lado):
                ap = aparatos + [elemento(clave, lado, pin, p)] if es_aparato(clave) else aparatos
                if sig is not None:
                    visitar(*sig, ap, vistos, False)

        visitar(clave, pin, lado, [], frozenset(), True)
        return out

    def inicio_señal(ref):
        s = señal(ref)
        r = resolver(ref[0], s.get("Sección"), s["Lado"])
        if r is None:
            return None
        return r[0], s.get("Pin", 0), r[1]

    def serializar(aparatos, dep):
        return [
            {
                "Sección": referencia(clave, dep),
                "Lado": lado,
                "Pines": {lado: pin_out, OPUESTO[lado]: pin_in},
            }
            for clave, lado, pin_in, pin_out in aparatos
        ]

    for dep, datos in dependencias.items():
        for sid, s in (datos.get("Señales") or {}).items():
            if s.get("Tipo") != "Entrada" or s.get("Clase") in CLASES_IGNORADAS:
                continue
            s.pop("Bañeras", None)
            inicio = inicio_señal((dep, sid)) if s.get("Lado") in OPUESTO else None
            if inicio is None:
                continue
            rutas = rutas_hasta_señal(*inicio)
            destinos_directa = {fin for fin, aparatos in rutas if directa(aparatos)}
            if len(destinos_directa) != 1:
                continue
            fin_directa = destinos_directa.pop()
            inicio_directa = inicio_señal(fin_directa)
            if inicio_directa is None:
                continue
            lista = secciones_directa(*inicio_directa)
            bañeras = {}
            for fin in dict.fromkeys(fin for fin, aparatos in rutas if not directa(aparatos)):
                if fin == fin_directa:
                    continue
                inicio_fin = inicio_señal(fin)
                if inicio_fin is None:
                    continue
                posiciones = []
                for aparatos in rutas_bañera(*inicio_fin, lista):
                    ruta = serializar(aparatos, dep)
                    if ruta not in posiciones:
                        posiciones.append(ruta)
                if posiciones:
                    bañeras[referencia(fin, dep)] = posiciones
            if bañeras:
                s["Bañeras"] = bañeras
