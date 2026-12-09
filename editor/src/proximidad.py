"""Cálculo automático de InicioProximidad sobre la configuración del enclavamiento.

Trabaja sobre los diccionarios JSON de las dependencias (``Secciones`` y
``Señales``), de modo que lo usan tanto el editor (export.py) como los
generadores a partir de la ruta de Open Rails (tdb2ence).
"""

try:
    from topology import normalize_connection
except ImportError:
    from editor.src.topology import normalize_connection


ORDEN_ASPECTOS = [
    "Parada",
    "RebaseAutorizado",
    "IndicadoraDesviada",
    "IndicadoraDirecta",
    "MovimientoAutorizado",
    "RebaseAutorizadoDestellos",
    "ParadaSelectiva",
    "ParadaSelectivaDestellos",
    "Precaución",
    "ParadaDiferida",
    "AnuncioParada",
    "AnuncioPrecaución",
    "PreanuncioParada",
    "VíaLibreCondicional",
    "VíaLibre",
]
ASPECTO_ANTERIOR_DEFECTO = {"Parada": "AnuncioParada", "AnuncioParada": "VíaLibre"}
# Señales que no tienen proximidad y que se atraviesan al buscar la anterior.
TIPOS_SIN_PROXIMIDAD = ("Retroceso", "Maniobra", "Topera")
OPUESTO = {"Par": "Impar", "Impar": "Par"}


def es_avanzada(señal):
    """Señal de Clase Avanzada: sin parada, en mitad de su sección."""
    return señal.get("Clase") == "Avanzada"


def calcular_proximidades(dependencias, sobrescribir=True, max_saltos=20):
    """Añade InicioProximidad a cada señal de ``dependencias`` (dep -> config).

    Partiendo de la señal en Parada frente a VíaLibre, se obtienen los
    aspectos que mostraría la señal anterior en cada caso (tabla
    AspectoAnteriorSeñal, o la tabla por defecto). Si coinciden, la
    proximidad empieza en la sección situada detrás de la señal; si no, se
    repite con cada señal que protege esa sección y esos dos aspectos.

    Las señales de Clase Avanzada (sin parada, en mitad de su sección) se
    encuentran al buscar hacia atrás antes que la señal de inicio de su
    sección; si la proximidad acaba en una de ellas, empieza en su propia
    sección, no en la anterior. Ellas no reciben InicioProximidad.

    Las referencias a secciones pueden ser locales, ``DEP:id`` u objetos
    ``{"Id", "InvertirParidad"}``. Las secciones de otra dependencia se
    devuelven como ``DEP:id``. Con ``sobrescribir=False`` se respetan las
    InicioProximidad ya definidas.
    """
    def resolver(dep, ref, lado):
        """(clave de sección, lado en esa sección) de una referencia, o None."""
        conexion = normalize_connection(ref, dep)
        if conexion is None:
            return None
        d, s = conexion["Id"].split(":", 1)
        if s not in (dependencias.get(d) or {}).get("Secciones", {}):
            return None
        return (d, s), (OPUESTO[lado] if conexion["InvertirParidad"] else lado)

    def seccion(clave):
        return dependencias[clave[0]]["Secciones"][clave[1]]

    bloqueos = {
        dep: {b.get("Colateral", "") + b.get("Vía", ""): b for b in (datos.get("Bloqueos") or [])}
        for dep, datos in dependencias.items()
    }

    def corta(clave, lado):
        """Sección de un bloqueo BAD/BLAD recorrida en contra de su SentidoPreferente."""
        b = bloqueos[clave[0]].get(seccion(clave).get("Bloqueo"))
        return b is not None and b.get("Tipo") in ("BAD", "BLAD") and lado != b.get("SentidoPreferente")

    indice = {}
    # Avanzadas: (sección, lado) -> señal, dentro de la sección.
    avanzadas = {}
    for dep, datos in dependencias.items():
        for sid, s in (datos.get("Señales") or {}).items():
            if s.get("Tipo") in TIPOS_SIN_PROXIMIDAD:
                continue
            sec = resolver(dep, s.get("Sección"), s.get("Lado", "Par"))
            if sec is not None and s.get("Lado") in OPUESTO:
                if es_avanzada(s):
                    avanzadas[(sec[0], sec[1])] = (dep, sid)
                else:
                    indice[(sec[0], s.get("Pin", 0), s["Lado"])] = (dep, sid)

    def detras(clave, pin, lado):
        """Secciones (con su lado) por detrás del pin de entrada de una sección recorrida hacia ``lado``."""
        js = seccion(clave)
        if js.get("Tipo") == "Aguja":
            if lado == js.get("Lado"):
                refs = [js.get("SecciónPunta")]
            else:
                talones = js.get("SeccionesTalón") or []
                refs = [talones[pin]] if pin < len(talones) else []
        elif js.get("Tipo") == "Cruzamiento":
            entrada = (js.get("Conexiones") or {}).get(OPUESTO[lado]) or []
            refs = [entrada[pin]] if pin < len(entrada) else []
        else:
            refs = (js.get("Conexiones") or {}).get(OPUESTO[lado]) or []
        return [r for r in (resolver(clave[0], ref, lado) for ref in refs) if r is not None]

    def entradas(clave, salida, lado):
        """Pines de entrada desde los que, recorriendo ``lado``, se sale hacia ``salida``."""
        js = seccion(clave)

        def es(ref):
            r = resolver(clave[0], ref, lado)
            return r is not None and r[0] == salida

        if js.get("Tipo") == "Aguja":
            if lado == js.get("Lado"):
                return [0] if any(es(r) for r in js.get("SeccionesTalón") or []) else []
            return [0, 1] if es(js.get("SecciónPunta")) else []
        if js.get("Tipo") == "Cruzamiento":
            salidas = (js.get("Conexiones") or {}).get(lado) or []
            return [i for i, r in enumerate(salidas) if es(r)]
        return [0]

    def protectoras(clave, lado, salida, vistos):
        """Señales que protegen ``clave`` (por donde se sale hacia ``salida``), atravesando las de maniobra.

        Una sección en la que hay que detenerse (``corta``) se devuelve como
        ``("Sección", clave)`` en lugar de buscar más atrás.
        """
        if clave in vistos or len(vistos) > 200:
            return []
        if corta(clave, lado):
            return [("Sección", clave)]
        # Recorriendo hacia atrás, la avanzada de la sección va antes que
        # su señal de inicio.
        if (clave, lado) in avanzadas:
            return [avanzadas[(clave, lado)]]
        vistos = vistos | {clave}
        out = []
        for pin in entradas(clave, salida, lado):
            out += protectoras_pin(clave, pin, lado, vistos)
        return out

    def protectoras_pin(clave, pin, lado, vistos):
        """Señal de inicio de ``clave`` entrando por ``pin``, o las de detrás."""
        senal = indice.get((clave, pin, lado))
        if senal is not None:
            return [senal]
        out = []
        for previa, lado_previa in detras(clave, pin, lado):
            out += protectoras(previa, lado_previa, clave, vistos)
        return out

    def anterior(senal, asp):
        s = dependencias[senal[0]]["Señales"][senal[1]]
        tabla = s.get("AspectoAnteriorSeñal") or ASPECTO_ANTERIOR_DEFECTO
        previo = ORDEN_ASPECTOS.index("AnuncioParada")
        # Valores como aspecto_extendido ("PreanuncioParada+80"): la velocidad no cuenta aquí.
        for k, v in sorted((ORDEN_ASPECTOS.index(k), ORDEN_ASPECTOS.index(v.split("+")[0])) for k, v in tabla.items()):
            if k <= asp:
                previo = v
        return previo

    def inicio(senal, asp1, asp2, saltos):
        s = dependencias[senal[0]]["Señales"][senal[1]]
        clave, lado = resolver(senal[0], s["Sección"], s["Lado"])
        asp1, asp2 = anterior(senal, asp1), anterior(senal, asp2)
        if es_avanzada(s):
            # En mitad de su sección: detrás de ella queda la propia sección.
            if asp1 >= asp2 or corta(clave, lado):
                return [clave]
            if saltos >= max_saltos:
                return []
            out = []
            for p in protectoras_pin(clave, s.get("Pin", 0), lado, frozenset({clave})):
                out += [p[1]] if p[0] == "Sección" else inicio(p, asp1, asp2, saltos + 1)
            return out
        atras = detras(clave, s.get("Pin", 0), lado)
        if not atras:
            return []
        if asp1 >= asp2:
            return [c for c, _ in atras]
        if saltos >= max_saltos:
            return []
        out = []
        for previa, lado_previa in atras:
            for p in protectoras(previa, lado_previa, clave, frozenset()):
                out += [p[1]] if p[0] == "Sección" else inicio(p, asp1, asp2, saltos + 1)
        return out

    parada, via_libre = ORDEN_ASPECTOS.index("Parada"), ORDEN_ASPECTOS.index("VíaLibre")
    for dep, datos in dependencias.items():
        for sid, s in (datos.get("Señales") or {}).items():
            if s.get("Tipo") in TIPOS_SIN_PROXIMIDAD or s.get("Lado") not in OPUESTO or es_avanzada(s):
                continue
            if not sobrescribir and s.get("InicioProximidad"):
                continue
            if resolver(dep, s.get("Sección"), s["Lado"]) is None:
                continue
            claves = inicio((dep, sid), parada, via_libre, 0)
            refs = list(dict.fromkeys(c[1] if c[0] == dep else f"{c[0]}:{c[1]}" for c in claves))
            if refs:
                s["InicioProximidad"] = refs
            else:
                s.pop("InicioProximidad", None)
