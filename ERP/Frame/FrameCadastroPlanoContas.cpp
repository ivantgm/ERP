#include "FrameCadastroPlanoContas.h"
#include "FramePesquisaPlanoContas.h"
#include "Util.h"
#include "FrameArvorePlanoContas.h"
#include "Vigencia.h"
#include <algorithm>
#include <set>

FrameCadastroPlanoContas::FrameCadastroPlanoContas(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "plano_contas", database)
{
    AdicionarBotao(L"Á&rvore", wxART_LIST_VIEW, [this] { MostrarArvore(); }, true);
    SetSize(FromDIP(wxSize(680, 340)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroPlanoContas::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaPlanoContas>(this, Database());
}

void FrameCadastroPlanoContas::MostrarArvore(void)
{
    FrameArvorePlanoContas arvore(this, Database(), TemRegistro() ? Cadastro().Chave(Registro()) : wxString());
    if (arvore.ShowModal() == wxID_OK && !arvore.Chave().empty()) {
        Abrir(arvore.Chave());
    }
}

static const size_t MAXIMO_CODIGO = 40; // da coluna codigo

wxString FrameCadastroPlanoContas::CodigoDe(const wxString& id)
{
    const DataSet dados = Database()->Execute("SELECT codigo FROM plano_contas WHERE u_delete IS NULL AND id = " + Database()->Escapar(id));
    return dados.linhas.empty() ? wxString() : dados.linhas[0][0];
}

wxString FrameCadastroPlanoContas::Numerar(const wxString& numero, const wxString& pai, const wxString& id)
{
    // Os excluidos tambem contam: podem voltar.
    const DataSet dados = Database()->Execute("SELECT numero FROM plano_contas WHERE " +
        (pai.empty() ? wxString("id_pai IS NULL") : "id_pai = " + Database()->Escapar(pai)) +
        (id.empty() ? wxString() : " AND id <> " + Database()->Escapar(id)));
    unsigned long maior = 0;
    size_t largura = 0;
    for (const auto& linha : dados.linhas) {
        unsigned long atual = 0;
        linha[0].ToULong(&atual);
        maior = std::max(maior, atual);
        largura = std::max(largura, linha[0].length());
    }
    if (largura == 0) { // a primeira: 1.1.01.001
        const size_t nivel = pai.empty() ? 0 : CodigoDe(pai).Freq('.') + 1;
        largura = nivel < 2 ? 1 : nivel == 2 ? 2 : 3;
    }
    wxString completo = numero.empty() ? wxString::Format("%lu", maior + 1) : numero;
    if (completo.length() < largura) { // com o mesmo tamanho, o codigo tambem deixa as contas em ordem
        completo.Pad(largura - completo.length(), '0', false);
    }
    return completo;
}

void FrameCadastroPlanoContas::AntesDeGravar(Json& registro)
{
    registro["nome"] = TextoDoJson(registro.at("nome")).Strip(wxString::both).utf8_string();
    const wxString numero = TextoDoJson(registro.at("numero")).Strip(wxString::both);
    if (!SoNumeros(numero)) {
        throw CampoException(L"O número da conta só pode ter números.", "/numero");
    }

    // Sobe da conta acima ate a raiz: se passar por esta, ela ficaria dentro dela mesma.
    const wxString id = TextoDoJson(registro.at("id"));
    const wxString pai = TextoDoJson(registro.at("pai").at("id"));
    std::set<wxString> vistas;
    for (wxString acima = pai; !acima.empty() && vistas.insert(acima).second;) {
        if (acima == id) {
            throw CampoException(L"Uma conta não pode ficar dentro dela mesma, nem de uma que está abaixo dela.", "/pai");
        }
        const DataSet dados = Database()->Execute("SELECT id_pai FROM plano_contas WHERE id = " + Database()->Escapar(acima));
        acima = dados.linhas.empty() ? wxString() : dados.linhas[0][0];
    }
    wxString codigo;
    if (!pai.empty()) {
        codigo = CodigoDe(pai);
        if (codigo.empty()) {
            throw CampoException(L"A conta acima foi excluída. Escolha outra.", "/pai");
        }
        codigo += ".";
    }
    ConferirUso(registro);
    const wxString completo = Numerar(numero, pai, id);
    codigo += completo;
    if (codigo.length() > MAXIMO_CODIGO) {
        throw CampoException(L"O código completo da conta passa de 40 caracteres. Use menos níveis.", "/numero");
    }
    registro["numero"] = completo.utf8_string();
    registro["codigo"] = codigo.utf8_string();
}

void FrameCadastroPlanoContas::ConferirUso(const Json& registro)
{
    const wxString uso = TextoDoJson(registro.at("uso_baixa"));
    if (uso.empty()) {
        return;
    }
    const DataSet dados = Database()->Execute("SELECT codigo, nome FROM plano_contas WHERE u_delete IS NULL AND uso_baixa = " +
        Database()->Escapar(uso) + " AND id <> " + Database()->Escapar(TextoDoJson(registro.at("id"))) + " LIMIT 1");
    if (!dados.linhas.empty()) {
        throw CampoException(wxString::Format(L"A conta \"%s %s\" já tem este uso na baixa. Tire o uso dela antes.", dados.linhas[0][0], dados.linhas[0][1]),
            "/uso_baixa");
    }
}

void FrameCadastroPlanoContas::AoGravar(const Json& registro)
{
    if (GetModo() == Modo::Edicao && registro.at("codigo") != Registro().at("codigo")) {
        AcertarAbaixo(TextoDoJson(registro.at("id")), TextoDoJson(registro.at("codigo")));
    }
}

void FrameCadastroPlanoContas::AcertarAbaixo(const wxString& id, const wxString& codigo)
{
    for (const auto& linha : Database()->Execute("SELECT id, numero FROM plano_contas WHERE id_pai = " + Database()->Escapar(id)).linhas) {
        const wxString novo = codigo + "." + linha[1];
        if (novo.length() > MAXIMO_CODIGO) {
            throw CampoException(wxString::Format(L"Com esta mudança, o código \"%s\", de uma conta abaixo desta, passa de 40 caracteres.",
                novo), "/pai");
        }
        Database()->Execute("UPDATE plano_contas SET codigo = " + Database()->Escapar(novo) + " WHERE id = " + Database()->Escapar(linha[0]));
        AcertarAbaixo(linha[0], novo);
    }
}

void FrameCadastroPlanoContas::AntesDeExcluir(const Json& registro)
{
    const wxString total = Database()->Execute("SELECT COUNT(*) FROM plano_contas WHERE u_delete IS NULL AND id_pai = " +
        Database()->Escapar(TextoDoJson(registro.at("id")))).linhas[0][0];
    if (total != "0") {
        throw ERPException(wxString::Format(L"Esta conta não pode ser excluída: ela tem %s conta(s) abaixo.", total));
    }
}

void FrameCadastroPlanoContas::AntesDeRestaurar(const Json& registro)
{
    ConferirUso(registro);
    const wxString pai = TextoDoJson(registro.at("pai").at("id"));
    if (!pai.empty() && CodigoDe(pai).empty()) {
        throw ERPException(wxString::Format(L"Esta conta fica dentro de \"%s\", que também foi excluída. Restaure primeiro a de cima.",
            TextoDoJson(registro.at("pai").at("nome"))));
    }
}
