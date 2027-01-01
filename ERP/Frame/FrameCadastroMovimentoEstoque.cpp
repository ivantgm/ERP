#include "FrameCadastroMovimentoEstoque.h"
#include "ClassDevolucaoCompra.h"
#include "ClassEfetivacaoCompra.h"
#include "FramePesquisaMovimentoEstoque.h"
#include "Util.h"
#include "Vigencia.h"
#include <wx/datetime.h>
#include <cmath>

using Json = FrameCadastroMovimentoEstoque::Json;

FrameCadastroMovimentoEstoque::FrameCadastroMovimentoEstoque(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "produto_estoque", database), estoque(*database)
{
    SetSize(FromDIP(wxSize(900, 520)));
    CentreOnParent();
}

std::unique_ptr<FramePesquisa> FrameCadastroMovimentoEstoque::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaMovimentoEstoque>(this, Database());
}

static wxString Texto(const Json& registro, const char* campo)
{
    return TextoDoJson(registro.at(Json::json_pointer(campo))).Strip(wxString::both);
}

void FrameCadastroMovimentoEstoque::AoIniciar(Json& registro)
{
    const DataSet dados = Database()->Execute("SELECT id FROM local_estoque WHERE u_delete IS NULL AND ativo = 1 LIMIT 2");
    if (dados.linhas.size() == 1) { // com um so, nao ha o que escolher
        Cadastro().PorColuna(registro, { "id_local", dados.linhas[0][0] });
    }
}

// ---- Sugestao do lote

wxString FrameCadastroMovimentoEstoque::LerDaTela(const char* campo)
{
    try {
        const Json valor = Formulario()->LerCampo(Json::json_pointer(campo));
        return TextoDoJson(valor.is_object() ? valor.at("id") : valor);
    }
    catch (const ERPException&) {
        return wxString(); // ainda vazio
    }
}

FrameCadastroMovimentoEstoque::Escolhas FrameCadastroMovimentoEstoque::LerEscolhas(void)
{
    const wxString tipo = LerDaTela("/tipo");
    const bool sai = tipo == "S" || tipo == "T";
    return { LerDaTela("/produto"), sai ? LerDaTela("/local") : wxString(), sai }; // na entrada, o local nao muda o lote
}

void FrameCadastroMovimentoEstoque::AoMudarModo(void)
{
    escolhas = LerEscolhas();
    Formulario()->AoAlterar([this] { AoAlterar(); }); // o formulario e refeito a cada registro
}

void FrameCadastroMovimentoEstoque::AoAlterar(void)
{
    if (GetModo() == Modo::Consulta || sugerindo) {
        return;
    }
    sugerindo = true;
    CallAfter([this] { // o campo ainda esta mudando
        try {
            SugerirLote();
        }
        catch (const ERPException& e) {
            wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        }
        sugerindo = false;
    });
}

void FrameCadastroMovimentoEstoque::SugerirLote(void)
{
    if (GetModo() == Modo::Consulta) {
        return;
    }
    const Escolhas novas = LerEscolhas();
    if (novas.produto == escolhas.produto && novas.local == escolhas.local && novas.sai == escolhas.sai) {
        return;
    }
    const bool mesmo_produto = novas.produto == escolhas.produto;
    escolhas = novas;
    const wxString lote = novas.sai && !novas.produto.empty() && !novas.local.empty() ? estoque.LoteParaSair(novas.produto, novas.local) : wxString();
    if ((lote.empty() && mesmo_produto) || lote == LerDaTela("/lote")) {
        return;
    }
    Json registro = Cadastro().Vazio(); // sem sugestao, esvazia o campo: o lote que estava e de outro produto
    Cadastro().PorColuna(registro, { "id_lote", lote });
    Formulario()->Preencher(Json::json_pointer("/lote"), registro.at("lote"));
}

// ---- Conferencias

void FrameCadastroMovimentoEstoque::RecusarEntrada(const Json& registro, const wxString& acao) const
{
    const wxString saida = Texto(registro, "/transferencia");
    if (!saida.empty()) {
        throw ERPException(wxString::Format(L"Esta é a entrada de uma transferência. Para %s, abra a saída dela, que é o movimento %s, e esta muda junto.",
            acao, saida));
    }
}

void FrameCadastroMovimentoEstoque::AntesDeEditar(const Json& registro)
{
    RecusarEntrada(registro, "alterar");
    ClassEfetivacaoCompra::RecusarMovimento(*Database(), Texto(registro, "/id"), L"mudá-lo");
    ClassDevolucaoCompra::RecusarMovimento(*Database(), Texto(registro, "/id"), L"mudá-lo");
}

void FrameCadastroMovimentoEstoque::AntesDeGravar(Json& registro)
{
    registro["historico"] = Texto(registro, "/historico").utf8_string();
    if (Texto(registro, "/data") > wxString(wxDateTime::Today().FormatISODate())) { // em ISO, a ordem do texto e a das datas
        throw CampoException(L"A data não pode ser depois de hoje.", "/data");
    }
    ConferirProduto(registro);
    ConferirLocais(registro);
    ConferirValores(registro);

    estoque.Esquecer();
    if (GetModo() == Modo::Edicao) {
        GuardarSaldos(Registro());
    }
    GuardarSaldos(registro);
}

void FrameCadastroMovimentoEstoque::ConferirProduto(const Json& registro) const
{
    const wxString produto = Texto(registro, "/produto/id"), lote = Texto(registro, "/lote/id");
    const DataSet dados = Database()->Execute("SELECT tipo, controle_lote, nao_controla_estoque FROM produto WHERE id = " + Database()->Escapar(produto));
    if (dados.linhas.empty()) {
        return; // quem avisa e o campo requerido
    }
    if (dados.linhas[0][0] == "K" || dados.linhas[0][0] == "C") {
        throw CampoException(L"O kit e o composto não têm estoque próprio: o saldo deles vem dos produtos que fazem parte. Lance o movimento nesses produtos.",
            "/produto");
    }
    if (dados.linhas[0][2] == "1") {
        throw CampoException(L"Este produto está marcado como Não controla estoque, e não tem movimento. Desmarque no cadastro dele para controlar.", "/produto");
    }
    const bool com_lote = dados.linhas[0][1] != "N";
    if (com_lote && lote.empty()) {
        throw CampoException(L"Escolha o lote. Este produto tem controle de lote.\n\nPara incluir um lote novo, tecle F2 no campo Lote.", "/lote");
    }
    if (!com_lote && !lote.empty()) {
        throw CampoException(L"Este produto está sem controle de lote. Deixe o lote vazio.", "/lote");
    }
    if (com_lote && Database()->Execute("SELECT 1 FROM produto_lote WHERE id = " + Database()->Escapar(lote) + " AND id_produto = " +
            Database()->Escapar(produto)).linhas.empty()) {
        throw CampoException(L"Este lote é de outro produto.", "/lote");
    }
}

void FrameCadastroMovimentoEstoque::ConferirLocais(const Json& registro) const
{
    const wxString destino = Texto(registro, "/destino/id"), local = Texto(registro, "/local/id");
    const bool transferencia = Texto(registro, "/tipo") == "T";
    if (transferencia && destino.empty()) {
        throw CampoException(L"Na transferência, escolha também o local de destino.", "/destino");
    }
    if (!transferencia && !destino.empty()) {
        throw CampoException(L"O local de destino é só da transferência. Deixe-o vazio ou mude o tipo.", "/destino");
    }
    if (transferencia && destino == local) {
        throw CampoException(L"O local de destino precisa ser diferente do local de onde o produto sai.", "/destino");
    }
    for (const char* campo : { "/local", "/destino" }) {
        const wxString id = Texto(registro, (std::string(campo) + "/id").c_str());
        if (id.empty() || (GetModo() == Modo::Edicao && id == Texto(Registro(), (std::string(campo) + "/id").c_str()))) {
            continue; // o que ja estava gravado continua
        }
        const DataSet dados = Database()->Execute("SELECT ativo, nome FROM local_estoque WHERE id = " + Database()->Escapar(id));
        if (!dados.linhas.empty() && dados.linhas[0][0] != "1") {
            throw CampoException(wxString::Format(L"O local \"%s\" não está ativo.", dados.linhas[0][1]), campo);
        }
    }
}

void FrameCadastroMovimentoEstoque::ConferirValores(Json& registro) const
{
    const wxString tipo = Texto(registro, "/tipo");
    double quantidade = 0;
    if (!ClassEstoque::LerNumero(Texto(registro, "/quantidade"), quantidade)) {
        return; // quem avisa e o campo requerido
    }
    if (std::abs(quantidade * 1000 - std::round(quantidade * 1000)) > 0.0001) {
        throw CampoException(L"A quantidade pode ter até 3 casas depois da vírgula.", "/quantidade");
    }
    if (quantidade == 0) {
        throw CampoException(L"A quantidade não pode ser zero.", "/quantidade");
    }
    if (tipo == "E" && quantidade < 0) {
        throw CampoException(L"A quantidade da entrada não pode ser negativa. Para tirar do estoque, use Saída ou Ajuste.", "/quantidade");
    }
    if ((tipo == "S" || tipo == "T") && quantidade > 0) {
        quantidade = -quantidade;
        registro["quantidade"] = quantidade;
    }

    const auto conferir = [&](const char* campo, const wxString& nome, bool aceita, const wxString& onde) {
        double valor = 0;
        if (!ClassEstoque::LerNumero(Texto(registro, campo), valor)) {
            return;
        }
        if (!aceita) {
            throw CampoException(wxString::Format(L"O campo \"%s\" é só %s. Deixe-o vazio.", nome, onde), campo);
        }
        if (valor < 0) {
            throw CampoException(wxString::Format(L"O campo \"%s\" não pode ser negativo.", nome), campo);
        }
    };
    conferir("/custo_unitario", L"Custo unitário", quantidade > 0, L"da entrada e do ajuste que aumenta o estoque");
    static const std::pair<const char*, const wchar_t*> CAMPOS[] = { { "/st/st_base", L"Base do ICMS ST" }, { "/st/st_aliquota", L"Alíquota" },
        { "/st/st_valor", L"Valor do ICMS ST" }, { "/st/icms_substituto", L"ICMS do substituto" }, { "/st/fcp_st_base", L"Base do FCP ST" },
        { "/st/fcp_st_valor", L"Valor do FCP ST" } };
    for (const auto& campo : CAMPOS) {
        conferir(campo.first, campo.second, tipo == "E", L"da entrada");
    }
    if (tipo != "E" && !Texto(registro, "/st/st_uf").empty()) {
        throw CampoException(L"O estado do ICMS ST é só da entrada. Deixe-o vazio.", "/st/st_uf");
    }
    ConferirPercentuais(registro, { { "/st/st_aliquota", L"Alíquota" } });
}

void FrameCadastroMovimentoEstoque::GuardarSaldos(const Json& registro)
{
    for (const char* local : { "/local/id", "/destino/id" }) {
        estoque.Guardar({ Texto(registro, "/produto/id"), Texto(registro, local), Texto(registro, "/lote/id") });
    }
}

void FrameCadastroMovimentoEstoque::AoGravar(const Json& registro)
{
    estoque.AcertarTransferencia(Texto(registro, "/id"));
    estoque.Conferir();
}

void FrameCadastroMovimentoEstoque::AntesDeExcluir(const Json& registro)
{
    RecusarEntrada(registro, "excluir");
    ClassEfetivacaoCompra::RecusarMovimento(*Database(), Texto(registro, "/id"), L"excluí-lo");
    ClassDevolucaoCompra::RecusarMovimento(*Database(), Texto(registro, "/id"), L"excluí-lo");
    estoque.Esquecer();
    GuardarSaldos(registro);
}

void FrameCadastroMovimentoEstoque::AoExcluir(const Json& registro)
{
    estoque.AcertarTransferencia(Texto(registro, "/id"));
    estoque.Conferir();
}
