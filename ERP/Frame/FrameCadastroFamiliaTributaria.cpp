#include "FrameCadastroFamiliaTributaria.h"
#include "FramePesquisaFamiliaTributaria.h"
#include "Util.h"
#include "Vigencia.h"
#include <set>

using Json = FrameCadastroFamiliaTributaria::Json;

static const char* REGRAS = "/regras";

FrameCadastroFamiliaTributaria::FrameCadastroFamiliaTributaria(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "familia_tributaria", database)
{
    SetSize(FromDIP(wxSize(900, 640)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroFamiliaTributaria::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaFamiliaTributaria>(this, Database());
}

// Condicoes que dizem quando a regra vale, menos o periodo.
static std::vector<wxString> Condicoes(const Json& regra)
{
    std::vector<wxString> condicoes = { TextoDoJson(regra.at("natureza").at("id")) };
    for (const char* campo : { "regime", "uf_origem", "destino", "uf_destino", "destinatario" }) {
        condicoes.push_back(TextoDoJson(regra.at(campo)));
    }
    return condicoes;
}

static bool TemST(const Json& regra)
{
    static const std::set<wxString> COM_ST = { "10", "30", "60", "70", "201", "202", "203", "500" };
    if (COM_ST.count(TextoDoJson(regra.at("cst_icms"))) || COM_ST.count(TextoDoJson(regra.at("csosn")))) {
        return true;
    }
    for (const auto& campo : regra.at("st").items()) {
        if (campo.key() != "mod_bc_st" && !TextoDoJson(campo.value()).empty()) { // ele ja vem preenchido
            return true;
        }
    }
    return false;
}

void FrameCadastroFamiliaTributaria::ConferirRegra(const Json& regra, const wxString& qual) const
{
    const auto falha = [&](const wxString& mensagem) { throw CampoException(qual + ": " + mensagem, REGRAS); };
    const wxString regime = TextoDoJson(regra.at("regime"));
    if (regime == "S" && !TextoDoJson(regra.at("cst_icms")).empty()) {
        falha(L"o regime Simples usa o CSOSN. Deixe o CST do ICMS vazio.");
    }
    if (regime == "N" && !TextoDoJson(regra.at("csosn")).empty()) {
        falha(L"o regime Normal usa o CST do ICMS. Deixe o CSOSN vazio.");
    }
    const wxString origem = TextoDoJson(regra.at("uf_origem")), destino = TextoDoJson(regra.at("uf_destino"));
    if (!origem.empty() && !destino.empty() && (origem == destino) != (TextoDoJson(regra.at("destino")) == "D")) {
        falha(L"o destino não combina com os estados de origem e de destino.");
    }
    try {
        ConferirVigencia(regra.at("vigencia_inicio"), regra.at("vigencia_fim"), REGRAS);
        ConferirPercentuais(regra, {
            { "/icms/aliq_icms", L"Alíquota do ICMS" }, { "/icms/reducao_bc", L"Redução da base do ICMS" },
            { "/icms/dif_icms", "Diferimento" }, { "/icms/aliq_cred_presumido", L"Crédito presumido" },
            { "/icms/aliq_icms_destino", L"Alíquota no destino" }, { "/icms/aliq_fcp", "FCP" },
            { "/st/aliq_icms_st", L"Alíquota da ST" }, { "/st/reducao_bc_st", L"Redução da base da ST" },
            { "/st/aliq_fcp_st", "FCP da ST" }, { "/st/aliq_st_retido", "ST retido" }, { "/st/aliq_fcp_st_retido", "FCP da ST retido" },
            { "/federais/aliq_pis", "PIS" }, { "/federais/aliq_cofins", "Cofins" } });
    }
    catch (const CampoException& e) { // o foco vai para a tabela das regras, que e o que ha na tela
        throw CampoException(qual + ": " + e.Mensagem(), REGRAS);
    }
    for (const char* campo : { "/st/mva", "/st/pauta_st", "/federais/aliq_ipi", "/reforma/aliq_is", "/reforma/valor_is" }) { // podem passar de 100
        if (TextoDoJson(regra.at(Json::json_pointer(campo))).StartsWith("-")) {
            falha(L"a MVA, a pauta, o IPI e o Seletivo não podem ser negativos.");
        }
    }
}

void FrameCadastroFamiliaTributaria::AntesDeGravar(Json& registro)
{
    const wxString ex_tipi = TextoDoJson(registro.at("ex_tipi")).Strip(wxString::both);
    if (!ex_tipi.empty() && (ex_tipi.length() < 2 || !SoNumeros(ex_tipi))) {
        throw CampoException(L"O EX TIPI tem 2 ou 3 números.", "/ex_tipi");
    }
    registro["ex_tipi"] = ex_tipi.utf8_string();

    const Json& regras = registro.at("regras");
    for (size_t i = 0; i < regras.size(); i++) {
        ConferirRegra(regras[i], wxString::Format(L"Regra que começa em %s", DataNaTela(regras[i].at("vigencia_inicio"))));
        for (size_t j = 0; j < i; j++) {
            if (Condicoes(regras[i]) == Condicoes(regras[j]) && PeriodosSeCruzam(
                    regras[i].at("vigencia_inicio"), regras[i].at("vigencia_fim"),
                    regras[j].at("vigencia_inicio"), regras[j].at("vigencia_fim"))) {
                throw CampoException(wxString::Format(L"Duas regras têm a mesma natureza (%s), regime, estados e destinatário, "
                    L"em períodos que se cruzam: as que começam em %s e %s.\n\nMude uma delas ou termine a mais antiga antes.",
                    TextoDoJson(regras[i].at("natureza").at("nome")), DataNaTela(regras[j].at("vigencia_inicio")),
                    DataNaTela(regras[i].at("vigencia_inicio"))), REGRAS);
            }
        }
    }
}

void FrameCadastroFamiliaTributaria::Gravar(void)
{
    const bool edicao = GetModo() == Modo::Edicao;
    const Json antes = Registro();
    FrameCadastro::Gravar();
    wxString mensagem;
    const Json& regras = Registro().at("regras");
    if (TextoDoJson(Registro().at("cest")).empty() && std::any_of(regras.begin(), regras.end(), TemST)) {
        mensagem = L"Ela tem regra de ST e está sem o CEST. Sem ele, a nota destes produtos não pode ser emitida.";
    }
    if (edicao && Registro() != antes) {
        const auto contar = [this](const wxString& filtro) {
            return Database()->Execute("SELECT COUNT(*) FROM produto WHERE u_delete IS NULL AND id_familia_tributaria = " +
                Database()->Escapar(TextoDoJson(Registro().at("id"))) + filtro).linhas[0][0];
        };
        const wxString total = contar(wxString());
        if (total != "0") {
            mensagem += (mensagem.empty() ? "" : "\n\n") + wxString::Format(L"A mudança vale para %s produto(s), nas próximas notas.", total);
        }
        const wxString origem = TextoDoJson(Registro().at("origem"));
        const wxString com_fci = origem == "3" || origem == "5" || origem == "8" ? wxString("0") : contar(" AND COALESCE(fci, '') <> ''");
        if (com_fci != "0") {
            mensagem += wxString::Format(L"\n\nProdutos com o número da FCI, que não vale para a origem %s: %s.", origem, com_fci);
        }
    }
    if (!mensagem.empty()) {
        CallAfter([this, mensagem] { // depois de a tela voltar para a consulta
            wxMessageBox(L"A família tributária foi gravada.\n\n" + mensagem, L"Atenção", wxOK | wxICON_WARNING, this);
        });
    }
}
