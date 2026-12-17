#include "cv.h"
#include "items.h"
#include "topology.h"
bool cv_libre(EstadoCV estado)
{
    return estado <= (parametros.prenormalizacion_libre ? EstadoCV::Prenormalizado : EstadoCV::Libre);
}
RemotaCV cv::get_estado_remota()
{
    RemotaCV r;
    r.CV_DAT = 1;
    r.CV_ME = me_pendiente ? 1 : 0;
    r.CV_BV = btv ? 1 : 0;
    r.CV_OCUP_TIPO = ocupacion_intempestiva ? 1 : 0;
    if (estado >= EstadoCV::Prenormalizado) r.CV_EST = 3;
    else r.CV_EST = 0;
    r.CV_DES = 0;
    r.CV_CEJES_AV = averia ? 1 : 0;
    r.CV_CEJES_PREN = estado == EstadoCV::Prenormalizado ? 1 : 0;
    r.CV_UC = 0;
    r.CV_NSEC = perdida_secuencia ? 1 : 0;
    return r;
}
RemotaCVA cv::get_estado_remota_agujas()
{
    RemotaCVA r;
    r.CVA_DAT = 1;
    r.CVA_ME = me_pendiente ? 1 : 0;
    r.CVA_R1 = 0;
    r.CVA_OCUP_TIPO = ocupacion_intempestiva ? 1 : 0;
    if (estado > EstadoCV::Prenormalizado) r.CVA_EST = 1;
    else r.CVA_EST = 0;
    r.CVA_R2 = 0;
    r.CVA_CEJES_AV = averia ? 1 : 0;
    r.CVA_CEJES_PREN = estado == EstadoCV::Prenormalizado ? 1 : 0;
    r.CVA_UC = 0;
    r.CVA_NSEC = perdida_secuencia ? 1 : 0;
    return r;
}
cv_impl::cv_impl(const id_elemento &id, const json &j) : cv(id, j.value("Tipo", id.id_corto.length() > 2 && id.id_corto.substr(0, 3) == "CVA" ? TipoSeccion::Aguja : TipoSeccion::Lineal)), topic("cv/"+id_to_mqtt(id.id)+"/state"), contador_ejes(j.contains("ContadoresEjes"))
{
    estado = estado_previo = EstadoCV::Ocupado;
    averia = true;
    subscribe("cv/"+id_to_mqtt(id.id)+"/action");
}
cv_impl_cv::cv_impl_cv(const id_elemento &id, const json &j) : cv_impl(id, j)
{
    subscribe("cv/"+id_to_mqtt(id.id)+"/field_state");
}
cv_impl_cejes::cv_impl_cejes(const id_elemento &id, const json &j) : cv_impl(id, j), cejes(j["ContadoresEjes"])
{
    num_ejes = {0, 0};
    ultimo_eje = {0, 0};
    ultimo_tren_liberado = {{0, 0}, {0,0}};
    tiempo_auto_prenormalizacion = j.value("PrenormalizaciónCV", parametros.diferimetro_prenormalizacion_cv / 1000) * 1000;
    tiempo_auto_prenormalizacion_tren = j.value("PrenormalizaciónCVTren", parametros.diferimetro_prenormalizacion_cv_tren / 1000) * 1000;
    fraccion_ejes_prenormalizacion = parametros.fraccion_ejes_prenormalizacion;
    normalizado = cejes.empty();
    perdida_secuencia = false;
    estado_raw = estado = estado_previo = cejes.empty() ? EstadoCV::Libre : EstadoCV::Ocupado;

    averia = false;
    lados<bool> lados_cejes;
    for (auto &[id, ceje] : cejes) {
        lados_cejes[ceje.lado] = true;

        if (ceje.ocupar) {
            ceje.desconexion = true;
            averia = true;
        }

        subscribe("cejes/"+id_to_mqtt(id)+"/event");
    }
    if (!lados_cejes[Lado::Impar] || !lados_cejes[Lado::Par]) topera = true;
}
void cv_impl_cejes::update()
{
    lados<bool> ocupado;
    ocupado[Lado::Impar] = num_ejes[Lado::Impar] > 0;
    ocupado[Lado::Par] = num_ejes[Lado::Par] > 0;
    for (auto &[id, ceje] : cejes) {
        if (ceje.averia || ceje.desconexion) {
            averia = true;
            ocupado[cejes[id].lado] = true;
        }
    }
    dependencias[id.dependencia]->set_alarma(TipoAlarma::CE, this, averia ? 2 : 0, true);
    if (ocupado[Lado::Impar] && ocupado[Lado::Par]) {
        estado_raw = EstadoCV::Ocupado;
    } else if (ocupado[Lado::Impar]) {
        estado_raw = EstadoCV::OcupadoImpar;
    } else if (ocupado[Lado::Par]) {
        estado_raw = EstadoCV::OcupadoPar;
    } else {
        estado_raw = normalizado ? EstadoCV::Libre : EstadoCV::Prenormalizado;
    }
    if (estado_raw > EstadoCV::Prenormalizado && !averia) {
        bool normalizar = true;
        for (auto lado : {Lado::Impar, Lado::Par}) {
            if (num_ejes[lado] == 0) continue;
            auto &arr = num_trenes[lado];
            if (arr.empty()) continue;
            if (arr.size() > 1 || arr[0] - num_ejes[lado] < fraccion_ejes_prenormalizacion * arr[0]) {
                normalizar = false;
                break;
            }
        }
        if (normalizar) estado_raw = EstadoCV::Prenormalizado;
    }
    if (estado_raw >= estado) {
        estado = estado_raw;
        send_state();
    } else if (timer_liberacion == nullptr) {
        timer_liberacion = set_timer([this]() {
            estado = estado_raw;
            if (!is_averia()) averia = false;
            timer_liberacion = nullptr;
            send_state();
        }, 1000);
    }
}
void from_json(const json &j, cv_impl_cejes::cejes_position &position)
{
    position.lado = j["Lado"];
    position.reverse = j.value("Reverse", false);
    position.liberar = j.value("Liberar", true);
    position.ocupar = j.value("Ocupar", true);
    if (j.contains("Sección")) {
        position.seccion = id_elemento(j["Sección"]);
        position.pin = j.value("Pin", 0);
    }
}
