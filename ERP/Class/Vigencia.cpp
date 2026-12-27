#include "Vigencia.h"
#include "DateTextCtrl.h"
#include "Util.h"
#include <wx/datetime.h>
#include <wx/tokenzr.h>
#include <algorithm>

using Json = nlohmann::ordered_json;

void ConferirVigencia(const Json& inicio, const Json& fim, const std::string& campo)
{
    const wxString comeca = TextoDoJson(inicio), termina = TextoDoJson(fim);
    if (!termina.empty() && termina < comeca) { // em ISO, a ordem do texto e a das datas
        throw CampoException(L"O fim da vigência não pode ser antes do início.", campo);
    }
}

bool PeriodosSeCruzam(const Json& inicio, const Json& fim, const Json& outro_inicio, const Json& outro_fim)
{
    const wxString termina = TextoDoJson(fim), outro_termina = TextoDoJson(outro_fim);
    return (termina.empty() || TextoDoJson(outro_inicio) <= termina) &&
        (outro_termina.empty() || TextoDoJson(inicio) <= outro_termina);
}

wxString DataNaTela(const Json& data)
{
    wxDateTime dia;
    const wxString texto = TextoDoJson(data);
    return dia.ParseISODate(texto) ? DateTextCtrl::DataParaTexto(dia) : texto;
}

void ConferirPeriodoLivre(ClassDatabase& database, const wxString& tabela, const wxString& condicao, const Json& registro, const wxString& de_quem)
{
    const wxString inicio = TextoDoJson(registro.at("vigencia_inicio"));
    if (inicio.empty()) {
        return; // quem avisa e o campo requerido
    }
    const wxString id = TextoDoJson(registro.at("id"));
    for (const auto& linha : database.Execute("SELECT vigencia_inicio, vigencia_fim FROM " + tabela + " WHERE u_delete IS NULL AND " +
            condicao + (id.empty() ? wxString() : " AND id <> " + database.Escapar(id))).linhas) {
        const Json outro_inicio = linha[0].Left(10).utf8_string(), outro_fim = linha[1].Left(10).utf8_string();
        if (PeriodosSeCruzam(registro.at("vigencia_inicio"), registro.at("vigencia_fim"), outro_inicio, outro_fim)) {
            throw CampoException(wxString::Format(L"Já existe uma alíquota %s neste período: a que começa em %s%s.\n\n"
                L"Termine a outra antes de esta começar.", de_quem, DataNaTela(outro_inicio),
                linha[1].empty() ? wxString(L" e não tem fim") : L" e vai até " + DataNaTela(outro_fim)), "/vigencia_inicio");
        }
    }
}

void ConferirPercentuais(const Json& registro, const std::vector<std::pair<std::string, wxString>>& campos)
{
    for (const auto& campo : campos) {
        wxString texto = TextoDoJson(registro.at(Json::json_pointer(campo.first)));
        texto.Replace(",", ".");
        double valor = 0; // com muitas casas, ele vem como texto
        if (texto.ToCDouble(&valor) && (valor < 0 || valor > 100)) {
            throw CampoException(wxString::Format(L"O campo \"%s\" precisa ser de 0 a 100.", campo.second), campo.first);
        }
    }
}

bool SoNumeros(const wxString& texto)
{
    return std::all_of(texto.begin(), texto.end(), [](const wxUniChar& letra) { return letra >= '0' && letra <= '9'; });
}

std::string AcertarInscricao(const Json& valor, size_t minimo, size_t maximo, const wxString& nome, const std::string& campo)
{
    wxString texto = TextoDoJson(valor);
    for (const char* sinal : { ".", "-", "/", " " }) {
        texto.Replace(sinal, "");
    }
    if (!texto.empty() && (!SoNumeros(texto) || texto.length() < minimo || texto.length() > maximo)) {
        throw CampoException(wxString::Format(L"%s: use só números, de %zu a %zu.", nome, minimo, maximo), campo);
    }
    return texto.utf8_string();
}

std::string AcertarNCMs(const Json& valor, const std::string& campo)
{
    wxString texto = TextoDoJson(valor), lista;
    texto.Replace(".", "");
    for (const wxString& ncm : wxStringTokenize(texto, " ,;/\t\r\n", wxTOKEN_STRTOK)) {
        if (!SoNumeros(ncm) || ncm.length() < 2 || ncm.length() > 8) {
            throw CampoException(wxString::Format(L"\"%s\" não serve como NCM. Use de 2 a 8 números, separados por espaço.", ncm), campo);
        }
        lista += (lista.empty() ? "" : " ") + ncm;
    }
    return lista.utf8_string();
}
