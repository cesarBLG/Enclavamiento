#include "remota.h"
#include "nlohmann/json.hpp"
#include "items.h"
#include <set>
#include <vector>
using nlohmann::json;
typedef std::pair<std::string, id_elemento> componente_remota;
std::vector<componente_remota> update_components;
std::set<componente_remota> update_components_set;
std::map<id_elemento, json> sigs;
std::map<id_elemento, json> imvs;
std::map<id_elemento, json> fmvs;
std::map<id_elemento, json> mls;
bool sendall = false;
void remota_cambio_elemento(std::string tipo, const id_elemento &id)
{
    componente_remota comp(tipo, id);
    if (update_components_set.insert(comp).second) update_components.push_back(comp);
}
void push(json &j, std::pair<ElementoRemota,id_elemento> comp, json j2)
{
    j2["Id"] = comp.second.id;
    j2["Tipo"] = (int)comp.first;
    j.push_back(j2);
}
void send_remota(std::string tipo, const json &msg)
{
    json j;
    j["Tipo"] = tipo;
    j["Mensaje"] = msg;
    send_message("remota/"+name, j.dump());
}
void remota_sendall()
{
    sendall = true;
}
bool push_seccion(json &j, seccion_via *sec)
{
    if (sec->tipo == TipoSeccion::Aguja) {
        push(j, {ElementoRemota::AG, sec->id}, json(((aguja*)sec)->get_estado_remota()));
    } else if (sec->tipo == TipoSeccion::Cruzamiento) {
        push(j, {ElementoRemota::CVX, sec->id}, json(((cruzamiento*)sec)->get_estado_remota()));
    } else {
        if (cvs.find(sec->id_cv) != cvs.end() && dependencias.find(sec->id_cv.dependencia) == dependencias.end()) return false;
        push(j, {ElementoRemota::CV, sec->id}, json(sec->get_estado_remota()));
    }
    return true;
}
void push_cv(json &j, cv_impl *cv)
{
    if (cv->tipo == TipoSeccion::Aguja)
        push(j, {ElementoRemota::CVA, cv->id}, json(cv->get_estado_remota_agujas()));
}
RespuestaMando procesar_mando(const std::string &client, std::string payload, bool from_ctc);
void handle_message_fec(const std::string client, const json &j)
{
    if (j == "desconexion") {
        procesar_mando(client, "desconexion", true);
        return;
    }
    if (j["Tipo"] == "EnvíoÓrdenes") {
        RespuestaMando res = procesar_mando(client, j["Mensaje"], true);
        json j1;
        switch (res) {
            case RespuestaMando::Aceptado:
                j1["Respuesta"] = 0;
                j1["Rechazo"] = 0;
                break;
            case RespuestaMando::MandoEspecialNecesario:
                j1["Respuesta"] = 1;
                j1["Rechazo"] = 0;
                break;
            case RespuestaMando::MandoEspecialNoPermitido:
                j1["Respuesta"] = 2;
                j1["Rechazo"] = 3;
                break;
            case RespuestaMando::MandoEspecialEnCurso:
                j1["Respuesta"] = 2;
                j1["Rechazo"] = 4;
                break;
            case RespuestaMando::OrdenDesconocida:
                j1["Respuesta"] = 2;
                j1["Rechazo"] = 2;
                break;
            default:
                j1["Respuesta"] = 2;
                j1["Rechazo"] = 1;
                break;
        }
        j1["Comando"] = j["Mensaje"];
        send_remota("RespuestaÓrdenes", j1);
    } else if (j["Tipo"] == "PeticiónEstadoCompleto") {
        sendall = true;
    } else if (j["Tipo"] == "ConfirmaciónMandoEspecial") {
        procesar_mando(client, "ME", true);
    } else if (j["Tipo"] == "CancelaciónMandoEspecial") {
        procesar_mando(client, "BL", true);
    }
}
void update_remota()
{
    json j;
    for (auto &[id, destino] : destinos_ruta) {
        auto r = json(destino->get_estado_remota());
        if (sendall || r != fmvs[id]) push(j, {ElementoRemota::FMV, id}, r);
        fmvs[id] = r;
    }
    for (auto &[id, sig] : señal_impls) {
        if (sig->clase == ClaseSeñal::Virtual) {
            auto r = json(sig->get_estado_remota_pv());
            if (sendall || r != sigs[id]) push(j, {ElementoRemota::PV, id}, r);
            sigs[id] = r;
        } else {
            auto r = json(sig->get_estado_remota_sig());
            if (sendall || r != sigs[id]) push(j, {ElementoRemota::SIG, id}, r);
            sigs[id] = r;
        }
        auto r = json(sig->get_estado_remota_imv());
        if (sendall || r != imvs[id]) push(j, {ElementoRemota::IMV, id}, r);
        imvs[id] = r;
    }
    for (auto &[id, sig] : avanzadas) {
        auto r = json(sig->get_estado_remota_sig());
        if (sendall || r != sigs[id]) push(j, {ElementoRemota::SIG, id}, r);
        sigs[id] = r;
    }
    for (auto &[id,ml] : maniobras_locales) {
        auto r = json(ml->get_estado_remota());
        if (sendall || r != mls[id]) push(j, {ElementoRemota::ML, id}, r);
        mls[id] = r;
    }
    if (sendall) {
        for (auto &[id, sec] : secciones) push_seccion(j, sec);
        for (auto &[id, cv] : cv_impls) push_cv(j, cv);
        for (auto &[id, bloq] : bloqueos) push(j, {ElementoRemota::BLQ, id}, json(bloq->get_estado_remota()));
        for (auto &[id, dep] : dependencias) {
            push(j, {ElementoRemota::DEP, id_elemento(id, "DEP")}, json(dep->get_estado_remota()));
            push(j, {ElementoRemota::IGA, id_elemento(id, "IGA")}, json(dep->get_estado_remota_iga()));
        }
        for (auto &[id, pn] : pns) push(j, {ElementoRemota::PN, id}, json(pn->get_estado_remota()));
    } else if (!update_components.empty()) {
        std::map<id_elemento, std::vector<seccion_via*>> secs_cv;
        std::map<id_elemento, std::vector<seccion_via*>> secs_blq;
        for (auto &[id, sec] : secciones) {
            secs_cv[sec->id_cv].push_back(sec);
            if (sec->bloqueo_asociado) secs_blq[*sec->bloqueo_asociado].push_back(sec);
        }
        std::set<id_elemento> secs_enviadas;
        auto enviar_seccion = [&](seccion_via *sec) {
            if (!secs_enviadas.insert(sec->id).second) return;
            if (push_seccion(j, sec) && sec->tipo == TipoSeccion::Aguja) remota_cambio_elemento("cv", sec->id_cv);
        };
        for (size_t i = 0; i < update_components.size(); i++) {
            auto &[tipo, id] = update_components[i];
            if (tipo == "sec") {
                auto it = secciones.find(id);
                if (it != secciones.end()) enviar_seccion(it->second);
            } else if (tipo == "cv") {
                auto it = secs_cv.find(id);
                if (it != secs_cv.end()) for (auto *sec : it->second) enviar_seccion(sec);
                auto it2 = cv_impls.find(id);
                if (it2 != cv_impls.end()) push_cv(j, it2->second);
            } else if (tipo == "blq") {
                auto it = secs_blq.find(id);
                if (it != secs_blq.end()) for (auto *sec : it->second) enviar_seccion(sec);
                auto it2 = bloqueos.find(id);
                if (it2 != bloqueos.end()) push(j, {ElementoRemota::BLQ, id}, json(it2->second->get_estado_remota()));
            } else if (tipo == "dep") {
                auto it = dependencias.find(id.dependencia);
                if (it != dependencias.end()) push(j, {ElementoRemota::DEP, id}, json(it->second->get_estado_remota()));
            } else if (tipo == "iga") {
                auto it = dependencias.find(id.dependencia);
                if (it != dependencias.end()) push(j, {ElementoRemota::IGA, id}, json(it->second->get_estado_remota_iga()));
            } else if (tipo == "pn") {
                auto it = pns.find(id);
                if (it != pns.end()) push(j, {ElementoRemota::PN, id}, json(it->second->get_estado_remota()));
            }
        }
    }
    update_components.clear();
    update_components_set.clear();
    if (!j.empty()) send_remota(sendall ? "EstadoCompleto" : "CambioEstado", j);
    sendall = false;
}
