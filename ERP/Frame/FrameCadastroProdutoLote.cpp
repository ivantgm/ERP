#include "FrameCadastroProdutoLote.h"
#include "ClassEstoque.h"
#include "ClassUsuario.h"
#include "FramePesquisaProdutoLote.h"
#include "Util.h"
#include "Vigencia.h"
#include <wx/datetime.h>

FrameCadastroProdutoLote::FrameCadastroProdutoLote(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "produto_lote", database)
{
    SetSize(FromDIP(wxSize(760, 280)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroProdutoLote::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaProdutoLote>(this, Database());
}

void FrameCadastroProdutoLote::AntesDeGravar(Json& registro)
{
    const wxString lote = TextoDoJson(registro.at("lote")).Strip(wxString::both), produto = TextoDoJson(registro.at("produto").at("id"));
    const wxString fabricacao = TextoDoJson(registro.at("fabricacao")), validade = TextoDoJson(registro.at("validade"));
    registro["lote"] = lote.utf8_string();
    if (produto.empty()) {
        return; // quem avisa e o campo requerido
    }

    const DataSet dados = Database()->Execute("SELECT tipo, controle_lote FROM produto WHERE id = " + Database()->Escapar(produto));
    if (!dados.linhas.empty()) {
        const wxString tipo = dados.linhas[0][0], controle = dados.linhas[0][1];
        if (tipo == "K" || tipo == "C") {
            throw CampoException(L"O kit e o composto não têm lote próprio. Cadastre os lotes dos produtos que fazem parte deles.", "/produto");
        }
        if (controle == "N") {
            throw CampoException(L"Este produto está sem controle de lote. Para usar lotes, mude o Controle de lote no cadastro dele.", "/produto");
        }
        if (controle == "V" && validade.empty()) {
            throw CampoException(L"Preencha a validade. O controle deste produto é por lote e validade.", "/validade");
        }
        if (controle == "L" && lote.empty()) {
            throw CampoException(L"Preencha o lote. O controle deste produto é só por lote.", "/lote");
        }
    }
    if (fabricacao > wxString(wxDateTime::Today().FormatISODate())) { // em ISO, a ordem do texto e a das datas
        throw CampoException(L"A fabricação não pode ser depois de hoje.", "/fabricacao");
    }
    if (!fabricacao.empty() && !validade.empty() && validade <= fabricacao) {
        throw CampoException(L"A validade precisa ser depois da fabricação.", "/validade");
    }
    if (GetModo() == Modo::Edicao && registro.at("produto").at("id") != Registro().at("produto").at("id") &&
        !Database()->Execute("SELECT 1 FROM produto_estoque WHERE u_delete IS NULL AND id_lote = " +
            Database()->Escapar(TextoDoJson(registro.at("id"))) + " LIMIT 1").linhas.empty()) {
        throw CampoException(L"O produto não pode mudar, porque este lote já tem movimentos de estoque.", "/produto");
    }
    ConferirRepetido(registro, false);
}

void FrameCadastroProdutoLote::ConferirRepetido(const Json& registro, bool restaurando)
{
    const wxString id = TextoDoJson(registro.at("id")), lote = TextoDoJson(registro.at("lote")), validade = TextoDoJson(registro.at("validade"));
    const wxString igual = lote.empty() ? "COALESCE(lote, '') = '' AND validade = " + Database()->Escapar(validade) :
        Database()->SqlMinusculas("lote") + " = " + Database()->SqlMinusculas(Database()->Escapar(lote));
    const DataSet dados = Database()->Execute("SELECT id, u_delete, ts_delete FROM produto_lote WHERE id_produto = " +
        Database()->Escapar(TextoDoJson(registro.at("produto").at("id"))) + " AND " + igual +
        (id.empty() ? wxString() : " AND id <> " + Database()->Escapar(id)) + (restaurando ? " AND u_delete IS NULL" : "") +
        " ORDER BY u_delete IS NOT NULL LIMIT 1");
    if (dados.linhas.empty()) {
        return;
    }
    const std::string campo = lote.empty() ? "/validade" : "/lote";
    const wxString qual = lote.empty() ? wxString::Format(L"um lote sem número que vence em %s", DataNaTela(registro.at("validade"))) :
        wxString::Format(L"o lote \"%s\"", lote);
    if (dados.linhas[0][1].empty()) {
        throw CampoException(wxString::Format(restaurando ? L"Não dá para restaurar: este produto já tem %s." : L"Este produto já tem %s.", qual), campo);
    }
    wxString quando = dados.linhas[0][2];
    const nlohmann::ordered_json dia = quando.Left(10).utf8_string();
    throw ExcluidoException(wxString::Format(L"Este produto já teve %s. Ele foi excluído por %s em %s.", qual,
        ClassUsuario(*Database()).Nome(dados.linhas[0][1]), DataNaTela(dia) + quando.Mid(10, 6)), campo, dados.linhas[0][0]);
}

void FrameCadastroProdutoLote::AntesDeExcluir(const Json& registro)
{
    const wxString saldo = ClassEstoque(*Database()).OndeTemSaldo("produto_lote", TextoDoJson(registro.at("id")));
    if (!saldo.empty()) {
        throw ERPException(wxString::Format(L"Este lote não pode ser excluído, porque ainda tem estoque: %s.", saldo));
    }
}

void FrameCadastroProdutoLote::AntesDeRestaurar(const Json& registro)
{
    ConferirRepetido(registro, true);
}
