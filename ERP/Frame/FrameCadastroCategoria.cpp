#include "FrameCadastroCategoria.h"
#include "FramePesquisaCategoria.h"
#include "Util.h"
#include <set>

static const wxString SEPARADOR = " > ";
static const size_t MAXIMO_CAMINHO = 500; // da coluna caminho

FrameCadastroCategoria::FrameCadastroCategoria(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "categoria", database)
{
    SetSize(FromDIP(wxSize(640, 300)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroCategoria::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaCategoria>(this, Database());
}

wxString FrameCadastroCategoria::CaminhoDe(const wxString& id)
{
    const DataSet dados = Database()->Execute("SELECT caminho FROM categoria WHERE u_delete IS NULL AND id = " + Database()->Escapar(id));
    return dados.linhas.empty() ? wxString() : dados.linhas[0][0];
}

void FrameCadastroCategoria::AntesDeGravar(Json& registro)
{
    const wxString nome = TextoDoJson(registro.at("nome")).Strip(wxString::both);
    if (nome.empty()) {
        return; // quem avisa e o campo requerido
    }
    if (nome.Contains(">")) {
        throw CampoException(L"O nome não pode ter o sinal >, que separa as categorias no caminho.", "/nome");
    }
    registro["nome"] = nome.utf8_string();

    // Sobe da categoria acima ate a raiz: se passar por esta, ela ficaria dentro dela mesma.
    const wxString id = TextoDoJson(registro.at("id"));
    const wxString pai = TextoDoJson(registro.at("pai").at("id"));
    std::set<wxString> vistas;
    for (wxString acima = pai; !acima.empty() && vistas.insert(acima).second;) {
        if (acima == id) {
            throw CampoException(L"Uma categoria não pode ficar dentro dela mesma, nem de uma que está abaixo dela.", "/pai");
        }
        const DataSet dados = Database()->Execute("SELECT id_pai FROM categoria WHERE id = " + Database()->Escapar(acima));
        acima = dados.linhas.empty() ? wxString() : dados.linhas[0][0];
    }
    wxString caminho = nome;
    if (!pai.empty()) {
        const wxString acima = CaminhoDe(pai);
        if (acima.empty()) {
            throw CampoException(L"A categoria acima foi excluída. Escolha outra.", "/pai");
        }
        caminho = acima + SEPARADOR + nome;
    }
    if (caminho.length() > MAXIMO_CAMINHO) {
        throw CampoException(L"O caminho completo da categoria passa de 500 letras. Use nomes menores ou menos níveis.", "/nome");
    }
    registro["caminho"] = caminho.utf8_string();
}

void FrameCadastroCategoria::AoGravar(const Json& registro)
{
    if (GetModo() == Modo::Edicao && registro.at("caminho") != Registro().at("caminho")) {
        AcertarAbaixo(TextoDoJson(registro.at("id")), TextoDoJson(registro.at("caminho")));
    }
}

void FrameCadastroCategoria::AcertarAbaixo(const wxString& id, const wxString& caminho)
{
    for (const auto& linha : Database()->Execute("SELECT id, nome FROM categoria WHERE id_pai = " + Database()->Escapar(id)).linhas) {
        const wxString novo = caminho + SEPARADOR + linha[1];
        if (novo.length() > MAXIMO_CAMINHO) {
            throw CampoException(wxString::Format(L"Com este nome, o caminho da categoria \"%s\", que está abaixo desta, passa de 500 letras.",
                linha[1]), "/nome");
        }
        Database()->Execute("UPDATE categoria SET caminho = " + Database()->Escapar(novo) + " WHERE id = " + Database()->Escapar(linha[0]));
        AcertarAbaixo(linha[0], novo);
    }
}

void FrameCadastroCategoria::AntesDeExcluir(const Json& registro)
{
    const wxString total = Database()->Execute("SELECT COUNT(*) FROM categoria WHERE u_delete IS NULL AND id_pai = " +
        Database()->Escapar(TextoDoJson(registro.at("id")))).linhas[0][0];
    if (total != "0") {
        throw ERPException(wxString::Format(L"Esta categoria não pode ser excluída: ela tem %s categoria(s) abaixo.", total));
    }
}

void FrameCadastroCategoria::AntesDeRestaurar(const Json& registro)
{
    const wxString pai = TextoDoJson(registro.at("pai").at("id"));
    if (!pai.empty() && CaminhoDe(pai).empty()) {
        throw ERPException(wxString::Format(L"Esta categoria fica dentro de \"%s\", que também foi excluída. Restaure primeiro a de cima.",
            TextoDoJson(registro.at("pai").at("caminho"))));
    }
}
