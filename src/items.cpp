#include <regex>
#include <sstream>
#include "items.h"
#include "log.h"
#include "remota.h"

std::map<id_elemento, cv*> cvs;
std::map<id_elemento, cv_impl*> cv_impls;
std::map<id_elemento, señal_fundamental*> señales;
std::map<id_elemento, señal_indicadora*> indicadoras;
std::map<id_elemento, señal_avanzada_sin_parada*> avanzadas;
std::map<id_elemento, señal_impl*> señal_impls;
std::map<id_elemento, bloqueo*> bloqueos;
std::set<ruta*> rutas;
std::map<id_elemento, maniobra_local*> maniobras_locales;
std::map<id_elemento, destino_ruta*> destinos_ruta;
std::map<id_elemento, estado_fin_ruta> estado_destinos_ruta;
std::map<id_elemento, seccion_via*> secciones;
std::map<id_elemento, aguja*> agujas;
std::map<std::string, dependencia*> dependencias;
std::map<id_elemento, pn_enclavado*> pns;
parametros_predeterminados parametros;

std::set<std::string> comandos_ruta = {"I","A","A1","A2","A3","A4","ER","ERA","ERA1","ERA2","ERA3","ERA4","R","RA","RA1","RA2","RA3","RA4","M","MA","MA1","MA2","MA3","MA4","FAI","ID"};
std::set<std::string> comandos_señal = {"CS","CSEÑ","NPS","BS","ABS","DS","SA","ASA","DAI","DAB","AFA"};
std::set<std::string> comandos_destino = {"BDE","BD","ABDE","ABD","BDS","ABDS","DEI"};
std::set<std::string> comandos_bloqueo = {"B","AB","CSB","NSB","PB","APB","NB","AS","AAS","CSP"};
std::set<std::string> comandos_seccion = {"BV","BIV","ABV","DIV","FO","AFO"};
std::set<std::string> comandos_aguja = {"MAG","AN","AI","MAT","ATN","ATI","MAE","ANE","AIE","BA","ABA","BIA","DIA"};
std::set<std::string> comandos_cv = {"BTV","ABTV","DTV","LC"};
std::set<std::string> comandos_ignorar_mando = {"C", "TML", "TME", "CML", "RML", "ME", "BL"};
std::set<std::string> comandos_ctc = {"C", "L", "AS", "AAS"};
std::set<std::string> comandos_local = {"TML", "TME", "CML", "RML"};
std::set<std::string> comandos_ml = {"ML", "AML", "AMLE"};
std::set<std::string> comandos_pn = {"APN", "CPN"};
std::set<std::string> comandos_dependencia = {"RAL","RA","LD","LN","BCA","DCA","SI","ASI","RST"};
std::set<std::string> comandos_estacion_cerrada = {"ASI","MAT","ATN","ATI"};

RespuestaMando mando(const std::vector<std::string> &ordenes, int me)
{
    std::string cmd = ordenes[0];
    if (comandos_cv.find(cmd) != comandos_cv.end()) {
        id_elemento id(ordenes[1], ordenes[2]);
        auto it = cvs.find(id);
        if (it != cvs.end()) return it->second->mando(ordenes[0], me);
    }
    if (comandos_bloqueo.find(cmd) != comandos_bloqueo.end()) {
        if (ordenes.size() == 3) {
            id_elemento id(ordenes[1],ordenes[2]);
            auto it = bloqueos.find(id);
            if (it != bloqueos.end()) return it->second->mando(ordenes[0], me);
        }
    }
    if (comandos_ruta.find(cmd) != comandos_ruta.end()) {
        auto it = dependencias.find(ordenes[1]);
        if (it != dependencias.end()) {
            if (ordenes.size() == 4) return it->second->mando_ruta(ordenes[2] ,ordenes[3], ordenes[0]);
            if (ordenes.size() == 5) return it->second->mando_ruta(ordenes[2], ordenes[3]+":"+ordenes[4], ordenes[0]);
        }
    }
    if (comandos_ml.find(cmd) != comandos_ml.end()) {
        id_elemento id(ordenes[1],ordenes[2]);
        auto it = maniobras_locales.find(id);
        if (it != maniobras_locales.end()) return it->second->mando(ordenes[0], me);
    }
    if (comandos_destino.find(cmd) != comandos_destino.end()) {
        id_elemento id(ordenes[1],ordenes[2]);
        auto it = destinos_ruta.find(id);
        if (it != destinos_ruta.end()) return it->second->mando(ordenes[0], me);
    }
    if (comandos_señal.find(cmd) != comandos_señal.end()) {
        if (ordenes.size() == 3) {
            id_elemento id(ordenes[1],ordenes[2]);
            auto it = señal_impls.find(id);
            if (it != señal_impls.end()) return it->second->mando(ordenes[0], me);
        }
    }
    if (comandos_seccion.find(cmd)  != comandos_seccion.end()) {
        if (ordenes.size() == 3) {
            id_elemento id(ordenes[1],ordenes[2]);
            auto it = secciones.find(id);
            if (it != secciones.end()) return it->second->mando(ordenes[0], me);
        }
    }
    if (comandos_aguja.find(cmd)  != comandos_aguja.end()) {
        if (ordenes.size() == 3) {
            id_elemento id(ordenes[1],ordenes[2]);
            auto it = agujas.find(id);
            if (it != agujas.end()) {
                auto resp = it->second->mando(ordenes[0], me);
                if (resp == RespuestaMando::Aceptado) dependencias[id.dependencia]->calcular_vinculacion_bloqueos();
                return resp;
            }
        }
    }
    if (comandos_pn.find(cmd)  != comandos_pn.end()) {
        if (ordenes.size() == 3) {
            id_elemento id(ordenes[1],ordenes[2]);
            auto it = pns.find(id);
            if (it != pns.end()) return it->second->mando(ordenes[0]);
        }
    }
    if (comandos_dependencia.find(cmd) != comandos_dependencia.end()) {
        if (ordenes.size() == 2) {
            auto it = dependencias.find(ordenes[1]);
            if (it != dependencias.end()) return it->second->mando(ordenes[0], me);
        }
    }
    return RespuestaMando::OrdenRechazada;
}
RespuestaMando procesar_mando(const std::string &client, std::string payload, bool from_ctc)
{
    if (payload == "desconexion") {
        for (auto &[id, dep] : dependencias) {
            estado_mando est = dep->mando_actual;
            if (est.central && from_ctc && est.puesto == client && !est.cedido) {
                est.cedido = "";
                dep->set_mando(est);
                log(id, "mando cedido a local por desconexion");
            }
        }
        return RespuestaMando::Aceptado;
    }
    auto ordenes = split(payload, ' ');
    if (ordenes.size() < 2) return RespuestaMando::OrdenDesconocida;

    auto it_dep = dependencias.find(ordenes[1]);
    if (it_dep == dependencias.end()) return RespuestaMando::OrdenDesconocida;
    log(client, payload, LOG_DEBUG);
    bool ignorar_mando = comandos_ignorar_mando.find(ordenes[0]) != comandos_ignorar_mando.end();
    if ((it_dep->second->mando_actual.central != from_ctc || it_dep->second->mando_actual.puesto != client) && !ignorar_mando) {
        log(payload, "no tiene el mando", LOG_WARNING);
        return RespuestaMando::NoMando;
    }

    if ((from_ctc && comandos_local.find(ordenes[0]) != comandos_local.end()) || (!from_ctc && comandos_ctc.find(ordenes[0]) != comandos_ctc.end())) {
        log(payload, "mando rechazado", LOG_WARNING);
        return RespuestaMando::OrdenRechazada;
    }

    bool me = false;
    if (ordenes[0] == "ME") {
        if (it_dep->second->mando_especial_pendiente != "") {
            payload = it_dep->second->mando_especial_pendiente;
            ordenes = split(payload, ' ');
            me = true;
            it_dep->second->mando_especial_pendiente = "";
        } else {
            return RespuestaMando::MandoEspecialNoPermitido;
        }
    } else if (ordenes[0] == "BL") {
        mando(split(it_dep->second->mando_especial_pendiente, ' '), -1);
        it_dep->second->mando_especial_pendiente = "";
        return RespuestaMando::Aceptado;
    } else if (it_dep->second->mando_especial_pendiente != "") {
        mando(split(it_dep->second->mando_especial_pendiente, ' '), -1);
        it_dep->second->mando_especial_pendiente = "";
        return RespuestaMando::MandoEspecialEnCurso;
    }

    RespuestaMando res = RespuestaMando::OrdenRechazada;
    if (ordenes[0] == "C") {
        if (from_ctc) {
            it_dep->second->set_mando({true, client, std::nullopt, false});
            log(ordenes[1], "mando central");
            res = RespuestaMando::Aceptado;
        }
    } else if (ordenes[0] == "TML") {
        if (!from_ctc && (it_dep->second->mando_actual.cedido == "" || it_dep->second->mando_actual.cedido == client)) {
            it_dep->second->set_mando({false, client, std::nullopt, false});
            log(ordenes[1], "mando local");
            res = RespuestaMando::Aceptado;
        }
    } else if (ordenes[0] == "TME") {
        if (!from_ctc && (it_dep->second->mando_actual.central || it_dep->second->mando_actual.puesto != client)) {
            if (me) {
                it_dep->second->set_mando({false, client, std::nullopt, true});
                log(ordenes[1], "mando local por emergencia");
                res = RespuestaMando::Aceptado;
            } else {
                res = RespuestaMando::MandoEspecialNecesario;
            }
        }
    } else if (ordenes[0] == "L") {
        if (from_ctc && !it_dep->second->mando_actual.cedido) {
            estado_mando est = it_dep->second->mando_actual;
            est.cedido = ordenes.size() > 2 ? ordenes[2] : "";
            it_dep->second->set_mando(est);
            log(ordenes[1], "mando cedido");
            res = RespuestaMando::Aceptado;
        }
    } else if (ordenes[0] == "CML") {
        if (from_ctc) {
        } else if (it_dep->second->mando_actual.central || it_dep->second->mando_actual.puesto != client) {
            log(payload, "no tiene el mando", LOG_WARNING);
            return RespuestaMando::NoMando;
        } else if(!it_dep->second->mando_actual.cedido) {
            estado_mando est = it_dep->second->mando_actual;
            est.cedido = ordenes.size() > 2 ? ordenes[2] : "";
            it_dep->second->set_mando(est);
            log(ordenes[1], "mando cedido");
            res = RespuestaMando::Aceptado;
        }
    } else if (ordenes[0] == "RML") {
        if (from_ctc) {
        } else if (it_dep->second->mando_actual.central) {
            log(payload, "no tiene el mando", LOG_WARNING);
            return RespuestaMando::NoMando;
        } else if (it_dep->second->mando_actual.puesto != client) {
            it_dep->second->set_mando({false, client, std::nullopt, false});
            log(ordenes[1], "mando local");
            res = RespuestaMando::Aceptado;
        }
    } else {
        if (it_dep->second->cerrada && comandos_estacion_cerrada.find(ordenes[0]) == comandos_estacion_cerrada.end()) {
            log(payload, "estación cerrada", LOG_WARNING);
            return RespuestaMando::NoMando;
        }
        res = mando(ordenes, me ? 1 : 0);
    }

    if (res == RespuestaMando::Aceptado) {
        if (me) log(payload, "mando especial confirmado", LOG_WARNING);
    } else if (res == RespuestaMando::MandoEspecialNecesario) {
        log(payload, "mando especial necesario", LOG_INFO);
        it_dep->second->mando_especial_pendiente = payload;
    } else if (res == RespuestaMando::MandoEspecialEnCurso) {
        log(payload, "mando especial en curso", LOG_WARNING);
    } else if (res == RespuestaMando::NoMando) {
        log(payload, "no tiene el mando", LOG_WARNING);
    } else {
        if (me) log(payload, "mando especial no permitido", LOG_WARNING);
        else log(payload, "mando rechazado", LOG_WARNING);
    }
    return res;
}
void handle_message(const std::string &topic, const std::string &payload)
{
    std::smatch match;

    std::regex mandoPattern(R"(^mando/([a-zA-Z0-9_-]+)$)");
    if (std::regex_match(topic, match, mandoPattern)) {
        auto ordenes = split(payload, '\n');
        for (auto &orden : ordenes) {
            procesar_mando(match[1], orden, false);
        }
        return;
    }

    std::regex cejesEventPattern(R"(^cejes/([a-zA-Z0-9_-]+/[a-zA-Z0-9_'-]+)/event$)");
    if (std::regex_match(topic, match, cejesEventPattern)) {
        id_elemento id = id_elemento(id_from_mqtt(match[1]));
        for (auto &kvp : cv_impls) {
            if (kvp.second->contador_ejes)
                ((cv_impl_cejes*)kvp.second)->message_cejes(id, payload);
        }
        return;
    }
    std::regex cvStatePattern(R"(^cv/([a-zA-Z0-9_-]+/[a-zA-Z0-9_'-]+)/state$)");
    if (std::regex_match(topic, match, cvStatePattern)) {
        id_elemento id = id_elemento(id_from_mqtt(match[1]));
        estado_cv ecv(json::parse(payload));
        auto it = cvs.find(id);
        if (it != cvs.end()) it->second->message_cv(ecv);
        for (auto &kvp : secciones) {
            kvp.second->message_cv(id, ecv);
        }
        for (auto &kvp : bloqueos) {
            kvp.second->message_cv(id, ecv);
        }
        for (auto &kvp : señal_impls) {
            kvp.second->message_cv(id, ecv);
        }
        for (auto *ruta : rutas) {
            ruta->message_cv(id, ecv);
        }
        return;
    }
    std::regex cvFieldStatePattern(R"(^cv/([a-zA-Z0-9_-]+/[a-zA-Z0-9_'-]+)/field_state$)");
    if (std::regex_match(topic, match, cvFieldStatePattern)) {
        id_elemento id = id_elemento(id_from_mqtt(match[1]));
        estado_cv ecv(json::parse(payload));
        auto it = cv_impls.find(id);
        if (it != cv_impls.end() && !it->second->contador_ejes)
            ((cv_impl_cv*)it->second)->message_cv_campo(ecv);
    }
    std::regex cvActionPattern(R"(^cv/([a-zA-Z0-9_-]+/[a-zA-Z0-9_'-]+)/action$)");
    if (std::regex_match(topic, match, cvActionPattern)) {
        id_elemento id = id_elemento(id_from_mqtt(match[1]));
        auto it = cv_impls.find(id);
        if (it != cv_impls.end()) it->second->message_cv(payload);
        return;
    }
    std::regex signalStatePattern(R"(^signal/([a-zA-Z0-9_-]+/[a-zA-Z0-9_'-]+)/state$)");
    if (std::regex_match(topic, match, signalStatePattern)) {
        id_elemento id = id_elemento(id_from_mqtt(match[1]));
        auto it = señales.find(id);
        if (it != señales.end()) it->second->message_señal(json::parse(payload));
        return;
    }
    std::regex inicioRutaPattern(R"(^signal/([a-zA-Z0-9_-]+/[a-zA-Z0-9_'-]+)/inicio$)");
    if (std::regex_match(topic, match, inicioRutaPattern)) {
        id_elemento id = id_elemento(id_from_mqtt(match[1]));
        auto it = señales.find(id);
        if (it != señales.end()) it->second->message_inicio(json::parse(payload));
        return;
    }
    std::regex signalRecPattern(R"(^signal/([a-zA-Z0-9_-]+/[a-zA-Z0-9_'-]+)/rec_aprec$)");
    if (std::regex_match(topic, match, signalRecPattern)) {
        id_elemento id = id_elemento(id_from_mqtt(match[1]));
        auto it = señal_impls.find(id);
        if (it != señal_impls.end()) it->second->set_reconocimiento_aprec(json::parse(payload));
        return;
    }
    std::regex signalFieldStatePattern(R"(^signal/([a-zA-Z0-9_-]+/[a-zA-Z0-9_'-]+)/field_state$)");
    if (std::regex_match(topic, match, signalFieldStatePattern)) {
        id_elemento id = id_elemento(id_from_mqtt(match[1]));
        auto it1 = señal_impls.find(id);
        if (it1 != señal_impls.end()) {
            json j = json::parse(payload);
            it1->second->message_señal_campo(j == "desconexion" ? 0u : (unsigned int)j);
        }
        auto it2 = avanzadas.find(id);
        if (it2 != avanzadas.end()) {
            json j = json::parse(payload);
            it2->second->message_señal_campo(j == "desconexion" ? 0u : (unsigned int)j);
        }
        return;
    }
    std::regex bloqueoStatePattern(R"(^bloqueo/([a-zA-Z0-9_-]+/[a-zA-Z0-9_'-]+)/state$)");
    if (std::regex_match(topic, match, bloqueoStatePattern)) {
        estado_bloqueo eb(json::parse(payload));
        id_elemento id = id_elemento(id_from_mqtt(match[1]));
        for (auto *ruta : rutas) {
            ruta->message_bloqueo(id, eb);
        }
        for (auto &kvp : secciones) {
            kvp.second->message_bloqueo(id, eb);
        }
        return;
    }
    std::regex bloqueoColateralPattern(R"(^bloqueo/([a-zA-Z0-9_-]+/[a-zA-Z0-9_'-]+)/colateral$)");
    if (std::regex_match(topic, match, bloqueoColateralPattern)) {
        id_elemento id = id_elemento(id_from_mqtt(match[1]));
        auto it = bloqueos.find(id);
        if (it != bloqueos.end()) it->second->message_colateral(json::parse(payload));
        return;
    }
    std::regex destinoStatePattern(R"(^destino/([a-zA-Z0-9_-]+/[a-zA-Z0-9_'-]+)/state$)");
    if (std::regex_match(topic, match, destinoStatePattern)) {
        id_elemento id = id_elemento(id_from_mqtt(match[1]));
        estado_fin_ruta est = json::parse(payload);
        estado_destinos_ruta[id] = est;
        for (auto &[_,ind] : indicadoras) {
            if (ind->tipo == TipoIndicadora::Direccion) ((indicadora_direccion*)ind)->message_destino(id, est);
        }
        return;
    }
    std::regex comprobacionPNPattern(R"(^pn/([a-zA-Z0-9_-]+/[a-zA-Z0-9_'-]+)/comprobacion$)");
    if (std::regex_match(topic, match, comprobacionPNPattern)) {
        id_elemento id = id_elemento(id_from_mqtt(match[1]));
        auto it = pns.find(id);
        if (it != pns.end()) it->second->message_pn(payload);
        return;
    }
    std::regex comprobacionAgujaPattern(R"(^aguja/([a-zA-Z0-9_-]+/[a-zA-Z0-9_'-]+)/comprobacion$)");
    if (std::regex_match(topic, match, comprobacionAgujaPattern)) {
        id_elemento id = id_elemento(id_from_mqtt(match[1]));
        auto it = agujas.find(id);
        if (it != agujas.end()) it->second->message_aguja(payload);
        return;
    }

    std::regex fecPattern(R"(^fec/([a-zA-Z0-9_-]+)$)");
    if (std::regex_match(topic, match, fecPattern)) {
        json j = json::parse(payload);
        handle_message_fec(match[1], j);
        return;
    }
}
void init_items_ordered(const json &j, std::string tipo)
{
    for (auto &[estacion, jdep] : j.items()) {
        if (!jdep.contains(tipo)) continue;
        bool estacion_ajena = dependencias.find(estacion) == dependencias.end();
        if (tipo == "CVs") {
            for (auto &[id, jcv] : jdep["CVs"].items()) {
                id_elemento ic(estacion,id);
                if (estacion_ajena) {
                    cvs[ic] = new cv(ic, TipoSeccion::Lineal);
                    subscribe("cv/"+id_to_mqtt(ic.id)+"/state");
                } else if (jcv.contains("ContadoresEjes")) {
                    cv_impls[ic] = new cv_impl_cejes(ic, jcv);
                    cvs[ic] = cv_impls[ic];
                } else {
                    cv_impls[ic] = new cv_impl_cv(ic, jcv);
                    cvs[ic] = cv_impls[ic];
                }
                if (jcv.contains("Alias"))
                    cvs[id_elemento::from_default_dep(jcv["Alias"], estacion)] = cvs[ic];
            }
        }
        if (tipo == "Secciones") {
            for (auto &[id, jsec] : jdep["Secciones"].items()) {
                id_elemento is(estacion,id);
                TipoSeccion tipo = jsec.value("Tipo", TipoSeccion::Lineal);
                if (tipo == TipoSeccion::Aguja) {
                    auto *ag = new aguja(is, jsec);
                    secciones[is] = ag;
                    agujas[is] = ag;
                } else if (tipo == TipoSeccion::Cruzamiento) {
                    secciones[is] = new cruzamiento(is, jsec);
                } else {
                    secciones[is] = new seccion_via(is, jsec, tipo);
                }
                if (jsec.contains("Alias"))
                    secciones[id_elemento::from_default_dep(jsec["Alias"], estacion)] = secciones[is];
            }
        }
        if (tipo == "PNs") {
            for (auto &[id, jpn] : jdep["PNs"].items()) {
                id_elemento ipn(estacion,id);
                pns[ipn] = new pn_enclavado(ipn, jpn);
            }
        }
        if (tipo == "Señales") {
            for (auto &[id, js] : jdep["Señales"].items()) {
                id_elemento is(estacion,id);
                ClaseSeñal clase = js.value("Clase", ClaseSeñal::AbsolutaFocos);
                if (clase == ClaseSeñal::Indicadora) {
                    if (estacion_ajena) continue;
                    indicadoras[is] = señal_indicadora::from_json(is, js);
                } else if (estacion_ajena) {
                    auto *señ = new señal_fundamental(is, js, clase);
                    señales[is] = señ;
                    subscribe("signal/"+id_to_mqtt(is.id)+"/state");
                    if (clase == ClaseSeñal::AbsolutaFocos || clase == ClaseSeñal::Virtual)
                        subscribe("signal/"+id_to_mqtt(is.id)+"/inicio");
                } else if (clase == ClaseSeñal::Avanzada) {
                    auto *señ = new señal_avanzada_sin_parada(is, js);
                    señales[is] = señ;
                    avanzadas[is] = señ;
                } else {
                    auto *señ = new señal_impl(is, js);
                    señales[is] = señ;
                    señal_impls[is] = señ;
                }
            }
        }
        if (tipo == "DestinosRuta") {
            for (auto &[id, jdest] : jdep["DestinosRuta"].items()) {
                id_elemento idd(estacion,id);
                if (estacion_ajena)
                    subscribe("destino/"+id_to_mqtt(idd.id)+"/state");
                else
                    destinos_ruta[idd] = new destino_ruta(idd, jdest);
            }
        }
        if (estacion_ajena) continue;
        if (tipo == "Bloqueos") {
            for (auto &jb : jdep["Bloqueos"]) {
                auto *b = new bloqueo(estacion, jb);
                bloqueos[b->id] = b;
                dependencias[estacion]->bloqueos[b->id] = b;
            }
        }
        if (tipo == "Rutas") {
            for (auto &jr : jdep["Rutas"]) {
                ruta *r = new ruta(estacion, jr);
                if (r->valid) dependencias[estacion]->rutas.insert(r);
            }
        }
        if (tipo == "ManiobrasLocales") {
            for (auto &[id,jml] : jdep["ManiobrasLocales"].items()) {
                id_elemento idml(estacion, id);
                maniobras_locales[idml] = new maniobra_local(estacion, id, jml);
            }
        }
    }
    for (auto &[estacion, jdep] : j.items()) {
        if (tipo == "Secciones") {
            for (auto &[id, jsec] : jdep["Secciones"].items()) {
                id_elemento is(estacion,id);
                if (agujas.find(is) != agujas.end() && jsec.contains("Escape")) {
                    aguja *a1 = agujas[is];
                    aguja *a2 = agujas[id_elemento::from_default_dep(jsec["Escape"], estacion)];
                    a1->set_escape(a2);

                    if (!jsec.contains("PuntosNegros")) {
                        punto_negro pt;
                        pt.seccion_afectada = a1;
                        pt.pin_ajeno = {a2->lado, 1};
                        pt.pin_propio = {a1->lado, 0};
                        pt.seccion_causante = a2->id.id;
                        agujas[is]->puntos_negros.push_back(pt);
                    }
                }
            }
        }
    }
}
void init_items(const json &j)
{
    parametros = j["ParámetrosPredeterminados"];
    if (j.contains("Dependencias")) {
        auto jdeps = j["Dependencias"];
        for (auto &[estacion, jdep] : jdeps.items()) {
            if (jdep.value("Controlada", true)) dependencias[estacion] = new dependencia(estacion, jdep);
        }
        init_items_ordered(jdeps, "CVs");
        init_items_ordered(jdeps, "Secciones");
        init_items_ordered(jdeps, "PNs");
        init_items_ordered(jdeps, "Señales");
        init_items_ordered(jdeps, "Bloqueos");
        init_items_ordered(jdeps, "DestinosRuta");
        init_items_ordered(jdeps, "Rutas");
        init_items_ordered(jdeps, "ManiobrasLocales");
    }
    std::map<std::string, cv_impl_cejes::cejes_position> cejes_to_pos;
    for (auto &[id, cv] : cv_impls) {
        if (!cv->contador_ejes) continue;
        for (auto &[id,ceje] : ((cv_impl_cejes*)cv)->cejes) {
            if (ceje.seccion.id != "") {
                cejes_to_pos[id] = ceje;
                continue;
            }
            auto it = señales.find(id);
            if (it != señales.end() && it->second->seccion->get_cv() == cv) {
                ceje.seccion = it->second->seccion->id;
                ceje.pin = it->second->pin;
                cejes_to_pos[id] = ceje;
            } else if (cv->secciones.size() == 1) {
                auto *sec = *cv->secciones.begin();
                auto &s = sec->all_outs[ceje.lado];
                if (s.size() == 1) {
                    ceje.seccion = sec->id;
                    ceje.pin = s.begin()->first;
                    cejes_to_pos[id] = ceje;
                }
            }
        }
    }
    for (auto &[id, cv] : cv_impls) {
        if (!cv->contador_ejes) continue;
        for (auto &[id,ceje] : ((cv_impl_cejes*)cv)->cejes) {
            if (ceje.seccion.id != "")
                continue;
            auto it = cejes_to_pos.find(id);
            if (it == cejes_to_pos.end()) continue;
            auto *sec = secciones[it->second.seccion];
            auto p = sec->get_seccion_in(it->second.lado, it->second.pin);
            if (p.first != nullptr && p.first->get_cv() == cv) {
                ceje.seccion = p.first->id;
                ceje.pin = p.first->get_in(sec, opp_lado(p.second));
            }
        }
    }
    for (auto &kvp : dependencias) {
        for (auto *ruta : kvp.second->rutas) {
            rutas.insert(ruta);
        }
    }
    for (auto &[id,sec] : secciones) {
        for (auto &pt : sec->puntos_negros) {
            punto_negro pt2 = pt;
            pt2.pin_ajeno = pt.pin_propio;
            pt2.pin_propio = pt.pin_ajeno;
            pt2.seccion_causante = sec->id;
            pt2.seccion_afectada = secciones[pt.seccion_causante];
            secciones[pt.seccion_causante]->puntos_negros.push_back(pt2);
        }
    }

    //std::stringstream managed_topics;
    for (auto &kvp : cv_impls) {
        managed_topics.insert(kvp.second->topic);
    }
    for (auto &kvp : señal_impls) {
        managed_topics.insert(kvp.second->topic);
        managed_topics.insert(kvp.second->topic_inicio);
    }
    for (auto &kvp : avanzadas) {
        managed_topics.insert(kvp.second->topic);
    }
    for (auto &kvp : indicadoras) {
        managed_topics.insert(kvp.second->topic);
    }
    for (auto &kvp : bloqueos) {
        managed_topics.insert(kvp.second->topic);
        managed_topics.insert(kvp.second->topic_colateral);
    }
    for (auto &kvp : destinos_ruta) {
        managed_topics.insert(kvp.second->topic);
    }
    for (auto &kvp : pns) {
        managed_topics.insert(kvp.second->topic);
    }
    for (auto &kvp : secciones) {
        if (kvp.second == nullptr || kvp.first != kvp.second->id) continue; // Omitir alias
        managed_topics.insert(kvp.second->topic);
    }
    managed_topics.insert("remota/"+name);
    std::stringstream topicstr;
    for (auto &top : managed_topics) {
        topicstr<<top<<"\n";
    }
    send_message("desconexion/"+name, topicstr.str(), 1, true);

    subscribe("mando/+");
    subscribe("fec/+");
}
int64_t last_sent_state;
void loop_items()
{
    for (auto &kvp : señal_impls) {
        kvp.second->update();
    }
    for (auto &kvp : avanzadas) {
        kvp.second->update();
    }
    for (auto &kvp : indicadoras) {
        kvp.second->update();
    }
    for (auto &kvp : dependencias) {
        kvp.second->update();
    }
    for (auto &kvp : maniobras_locales) {
        kvp.second->update();
    }
    for (auto &kvp : destinos_ruta) {
        kvp.second->update();
    }
    for (auto &kvp : secciones) {
        if (kvp.second == nullptr || kvp.first != kvp.second->id) continue; // Omitir alias
        kvp.second->update();
    }
    int64_t now = get_milliseconds();
    if (now - last_sent_state > 30000) {
        for (auto &kvp : cv_impls) {
            kvp.second->send_state();
        }
        for (auto &kvp : señal_impls) {
            kvp.second->send_state();
        }
        for (auto &kvp : indicadoras) {
            kvp.second->send_state();
        }
        for (auto &kvp : bloqueos) {
            kvp.second->send_state();
        }
        for (auto &kvp : dependencias) {
            kvp.second->send_state();
        }
        for (auto &kvp : destinos_ruta) {
            kvp.second->send_state();
        }
        for (auto &kvp : pns) {
            kvp.second->send_state();
        }
        for (auto &kvp : secciones) {
            if (kvp.second == nullptr || kvp.first != kvp.second->id) continue; // Omitir alias
            kvp.second->send_state();
        }
        remota_sendall();
        last_sent_state = now;
    }
    update_remota();
}
