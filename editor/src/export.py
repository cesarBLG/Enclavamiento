"""Exporta el grafo geométrico de vías al formato de enclavamiento."""

from typing import List
from items import Item, Aguja, Cruzamiento, CvLineal, Lado, Señal, SeccionVia, Bloqueo, Topera, TipoSeñal

def conectados(first, second):
    p1, a1 = first
    p2, a2 = second
    return p1.close_to(p2) and a1.close_to(a2.opposite())

def get_conexiones(sec, secciones):
    """Devuelve las parejas (sección vecina, puerto vecino) de cada puerto."""
    conex = []
    for out, pos in enumerate(sec.get_outs()):
        for sec2 in secciones:
            if sec2 is sec:
                continue
            for out2, pos2 in enumerate(sec2.get_outs()):
                if conectados(pos, pos2):
                    conex.append((sec2, out2))
                    break
            else:
                continue
            break
        else:
            conex.append((None,None))
    return conex

def lado_out(item, out):
    if item.lado is None:
        return None
    if out in item.get_oriented_connections(False):
        return item.lado
    else:
        return item.lado.opp_lado()

def lado_in(item, out):
    if item.lado is None:
        return None
    return lado_out(item, out).opp_lado()

def get_out(item, sec):
    for out, pos in enumerate(item.get_outs()):
        for out2, pos2 in enumerate(sec.get_outs()):
            if conectados(pos, pos2):
                return out
    return None

def asignar_lado(secciones, conexiones):
    roots = [sec for sec in secciones if sec.lado is not None]

    def visit(sec):
        for lado in (Lado.Impar, Lado.Par):
            outs = sec.get_oriented_connections(lado != sec.lado)

            for out in outs:
                sec2, out2 = conexiones[sec][out]
                if sec2 is None or sec2.lado is not None:
                    continue
                if out2 in sec2.get_oriented_connections(False):
                    sec2.lado = lado.opp_lado()
                else:
                    sec2.lado = lado
                visit(sec2)

    for root in roots:
        visit(root)


def get_siguientes_secciones(sec, lado, secciones, conexiones):
    """Obtiene las secciones siguientes desde el lado solicitado.

    Los CV sin identificador se tratan como tramos auxiliares y se atraviesan.
    """
    outs = sec.get_oriented_connections(lado != sec.lado)
    sigs = []
    for i, out in enumerate(outs):
        sec2, out2 = conexiones[sec][out]
        if sec2 is None or sec2.lado is None:
            continue
        lado2 = lado_in(sec2, out2)
        while len(sigs) < i:
            sigs.append(None)
        if isinstance(sec2, CvLineal) and not sec2.id.id_corto:
            tmp = get_siguientes_secciones(sec2, lado2, secciones, conexiones)
            if len(tmp) > 0 and tmp[0] is not None:
                sigs.append((tmp[0][0], tmp[0][1] ^ (lado != lado2)))
        else:
            sigs.append((sec2.id, lado != lado2))
    return sigs


def serialize_connection(connection):
    if connection is None:
        return ""
    if isinstance(connection, tuple):
        ident, invert = connection
    else:
        ident, invert = connection, False
    if ident is None:
        return None
    return {"Id": ident.id, "InvertirParidad": True} if invert else ident.id


def serialize_connections(connections):
    return [serialize_connection(connection) for connection in connections]

def get_seccion_pin_lado(out, sec, conexiones):
    for rev in (False, True):
        outs = sec.get_oriented_connections(rev)
        if out not in outs:
            continue
        idx = outs.index(out)
        if isinstance(sec, CvLineal) and not sec.id.id_corto:
            out_opp = sec.get_oriented_connections(not rev)[0]
            sec2, out2 = conexiones[sec][out_opp]
            if not sec2:
                return None, None, None
            return get_seccion_pin_lado(out2, sec2, conexiones)
        else:
            return sec, idx, sec.lado if rev else sec.lado.opp_lado()
    return None, None, None


def generar_config_ence(itemlist: List[Item]):
    secciones = [item for item in itemlist if isinstance(item, SeccionVia)]
    conexiones = {item: get_conexiones(item, secciones) for item in secciones}
    asignar_lado(secciones, conexiones)

    config = {}

    def get_config(dep, kind):
        return config.setdefault(dep, {}).setdefault(kind, {})
    def get_config_list(dep, kind):
        return config.setdefault(dep, {}).setdefault(kind, [])

    señales = {}
    señales_xref = {}
    for item in itemlist:
        if isinstance(item, Señal):
            for sec in secciones:
                for out, pos in enumerate(sec.get_outs()):
                    if conectados(item.get_outs()[0], pos):
                        section, pin, lado = get_seccion_pin_lado(out, sec, conexiones)
                        if section is None or lado is None:
                            continue
                        señales[item] = (section, pin, lado)
                        señales_xref[(section, pin, lado)] = item
                        break
                else:
                    continue
                break

    def compute_protecting_signals(sec: SeccionVia, out0: int):
        prev_signals = []
        lado = lado_out(sec, out0)
        outs = sec.get_oriented_connections(lado == sec.lado)
        for i, out in enumerate(outs):
            if not (min(out, out0), max(out, out0)) in sec.get_connections():
                continue
            señal = señales_xref.get((sec, i, lado))
            if señal is not None and señal.tipo_señal not in [TipoSeñal.Retroceso, TipoSeñal.Maniobra]:
                prev_signals.append(señal)
                continue
            sec2, out2 = conexiones[sec][out]
            if sec2 is None or sec2.lado is None:
                continue
            prev_signals += compute_protecting_signals(sec2, out2)
        return prev_signals
    def get_inicio_proximidad(señal, asp1=0, asp2=14):
        aspectos = [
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
            "AnuncioPrecaucion",
            "PreanuncioParada",
            "VíaLibreCondicional",
            "VíaLibre",
        ]
        if señal.aspecto_anterior_señal:
            asp_table = señal.aspecto_anterior_señal
        else:
            asp_table = {"Parada": "AnuncioParada", "AnuncioParada": "VíaLibre"}
        asp_table = [(aspectos.index(k), aspectos.index(v)) for k, v in asp_table.items()]
        asp_table.sort(key=lambda x: x[0])
        def get_prev(asp):
            prev = aspectos.index("AnuncioParada")
            for (k, v) in asp_table:
                if k <= asp:
                    prev = v
            return prev

        asp1 = get_prev(asp1)
        asp2 = get_prev(asp2)
        sec, pin, lado = señales[señal]
        out = sec.get_oriented_connections(lado == sec.lado)[pin]
        sec2, out2 = conexiones[sec][out]
        if sec2 is None:
            return []
        if asp1 >= asp2:
            return [sec2.id.id]
        prox = []
        for signal in compute_protecting_signals(sec2, out2):
            prox += get_inicio_proximidad(signal, asp1, asp2)
        return prox

    for item in itemlist:
        if isinstance(item, Señal):
            if item in señales:
                section, pin, lado = señales[item]
                get_config(item.id.dep, "Señales")[item.id.id_corto] = {
                    "Tipo": item.tipo_señal.name,
                    "Sección": section.id.id,
                    "Pin": pin,
                    "Lado": lado.name,
                }
                signal_config = get_config(item.id.dep, "Señales")[item.id.id_corto]
                foco_codes = {"V": "V", "R": "R", "B": "B", "Az": "Az", "A": "A"}
                if (len(item.focos) > 0):
                    signal_config["Focos"] = "".join(foco_codes[f] for f in ("V", "R", "B", "Az", "A") if f in item.focos)
                if item.aspectos_pantalla:
                    signal_config["AspectosPantalla"] = list(item.aspectos_pantalla)
                if item.aspecto_anterior_señal:
                    signal_config["AspectoAnteriorSeñal"] = dict(item.aspecto_anterior_señal)
                if not item.inicio_ruta:
                    signal_config["RutaNecesaria"] = False
                if item.itinerarios_desviada:
                    signal_config["ItinerariosDesviada"] = True
                if item.inicio_proximidad:
                    signal_config["InicioProximidad"] = list(item.inicio_proximidad)
                elif item.tipo_señal not in [TipoSeñal.Retroceso, TipoSeñal.Maniobra]:
                    prox = get_inicio_proximidad(item)
                    if len(prox) > 0:
                        signal_config["InicioProximidad"] = prox
            if item.final_ruta:
                get_config(item.id.dep, "DestinosRuta")[item.id.id_corto] = {"Tipo": "Señal"}
        elif isinstance(item, CvLineal):
            if item.lado is None or not item.id.id_corto:
                continue
            sec = {"Conexiones": {}}
            for lado in (Lado.Impar, Lado.Par):
                sec["Conexiones"][lado.name] = serialize_connections(get_siguientes_secciones(item, lado, secciones, conexiones))
            get_config(item.id.dep, "Secciones")[item.id.id_corto] = sec
            get_config(item.id.dep, "CVs")[item.get_cv().id_corto] = {}
        elif isinstance(item, Aguja):
            if item.lado is None:
                continue
            sec = {"Tipo": "Aguja", "Lado": item.lado.name}
            if item.get_cv() is not None:
                sec["CV"] = item.get_cv().id
            tip = get_siguientes_secciones(item, item.lado.opp_lado(), secciones, conexiones)
            if tip and tip[0] is not None:
                sec["SecciónPunta"] = serialize_connection(tip[0])
            sec["SeccionesTalón"] = serialize_connections(
                get_siguientes_secciones(item, item.lado, secciones, conexiones)
            )
            get_config(item.id.dep, "Secciones")[item.id.id_corto] = sec
            if item.get_cv() is not None:
                get_config(item.id.dep, "CVs")[item.get_cv().id_corto] = {}
        elif isinstance(item, Cruzamiento):
            sec = {"Tipo": "Cruzamiento"}
            if item.get_cv() is not None:
                sec["CV"] = item.get_cv().id
            sec["Conexiones"] = {
                lado.name: serialize_connections(
                    get_siguientes_secciones(item, lado, secciones, conexiones)
                )
                for lado in (Lado.Impar, Lado.Par)
            }
            get_config(item.id.dep, "Secciones")[item.id.id_corto] = sec
            if item.get_cv() is not None:
                get_config(item.id.dep, "CVs")[item.get_cv().id_corto] = {
                    "Tipo": "Cruzamiento"
                }
        elif isinstance(item, Topera):
            get_config(item.id.dep, "DestinosRuta")[item.id.id_corto] = {"Tipo": "FinalVía"}
        elif isinstance(item, Bloqueo):
            get_config(item.id.dep, "DestinosRuta")[item.id.id_corto] = {"Tipo": "Colateral"}
            for sec in secciones:
                for out, pos in enumerate(sec.get_outs()):
                    if conectados(item.get_outs()[0], pos):
                        section, pin, lado = get_seccion_pin_lado(out, sec, conexiones)
                        if section is None or lado is None:
                            continue
                        bloqueo_config = {}
                        bloqueo_config["Lado"] = lado.name
                        bloqueo_config["CVs"] = []
                        sec2, in2 = sec,out
                        colateral = None
                        while isinstance(sec2, CvLineal) and colateral is None:
                            bloqueo_config["CVs"].append(sec2.id.id)
                            for item2 in itemlist:
                                if isinstance(item2, Bloqueo) and conectados(item2.get_outs()[0], sec2.get_outs()[1-in2]):
                                    colateral = item2.id.dep
                                    break
                            else:
                                sec2, in2 = conexiones[sec2][1-in2]
                        if colateral is None:
                            import re
                            match = re.match(r"([A-Za-z]+)(\d*)", item.id.id_corto)
                            if match:
                                colateral = match.group(1)
                        bloqueo_config["Colateral"] = colateral
                        if not item.id.id_corto.startswith(colateral):
                            continue
                        via = item.id.id_corto[len(colateral):]
                        if len(via) > 0:
                            bloqueo_config["Vía"] = via
                        bloqueo_config["Tipo"] = item.tipo_bloqueo
                        if item.tipo_bloqueo in Bloqueo.TIPOS_CON_SENTIDO:
                            sentido = (lado if item.sentido_preferente == "Emisor"
                                       else lado.opp_lado())
                            bloqueo_config["SentidoPreferente"] = sentido.name
                        bloqueo_config["CVsEntrada"] = item.cvs_entrada
                        bloqueo_config["NormalizaciónEscapeAutomática"] = item.normalizacion_escape_automatica
                        bloqueo_config["Deslizamiento"] = item.deslizamiento_bloqueo
                        get_config_list(item.id.dep, "Bloqueos").append(bloqueo_config)
    return config
