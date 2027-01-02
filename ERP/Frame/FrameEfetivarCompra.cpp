#include "FrameEfetivarCompra.h"
#include "ClassRegistro.h"
#include "Util.h"

using Json = ClassEfetivacaoCompra::Json;

static wxString Dinheiro(const Json& valor)
{
    return FormatarNumero(Decimal::DoJson(valor).Texto(2), 2);
}

static wxString Resumo(const ClassEfetivacaoCompra::Previa& previa)
{
    const Json& financeiro = previa.compra.at("financeiro");
    const size_t parcelas = financeiro.at("gera_financeiro") == true ? financeiro.at("parcelas").size() : 0;
    const wxString numero = TextoDoJson(previa.compra.at("numero"));
    wxString texto = (numero.empty() ? wxString("Compra sem nota") : "Nota " + numero) + ", de " + TextoDoJson(previa.compra.at("fornecedor").at("nome")) + ".\n";
    texto += previa.movimentos == 0 ? wxString(L"Nada entra no estoque.") : previa.movimentos == 1 ? wxString("1 entrada no estoque.") :
        wxString::Format("%zu entradas no estoque.", previa.movimentos);
    texto += "\n";
    texto += parcelas == 0 ? wxString(L"Nada entra no contas a pagar.") : wxString::Format(parcelas == 1 ? L"%zu conta a pagar, de R$ %s." :
        L"%zu contas a pagar, no total de R$ %s.", parcelas, Dinheiro(previa.compra.at("valores").at("v_total")));
    static const size_t MAXIMO = 8; // para a janela caber na tela
    for (size_t i = 0; i < previa.pedidos.size() && i < MAXIMO; i++) {
        texto += "\n" + previa.pedidos[i];
    }
    if (previa.pedidos.size() > MAXIMO) {
        texto += wxString::Format(L"\nE mais %zu itens de pedidos.", previa.pedidos.size() - MAXIMO);
    }
    return texto;
}

FrameEfetivarCompra::FrameEfetivarCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const ClassEfetivacaoCompra::Previa& previa)
    : FrameBasico(parent, wxID_ANY, "Efetivar a compra " + TextoDoJson(previa.compra.at("id")), wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER)
{
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    wxStaticText* resumo = new wxStaticText(this, wxID_ANY, wxEmptyString);
    resumo->SetLabelText(Resumo(previa));
    principal->Add(resumo, 0, wxEXPAND | wxALL, 10);

    if (previa.precos.empty()) {
        principal->Add(new wxStaticText(this, wxID_ANY, L"Nenhum preço de produto muda."), 0, wxLEFT | wxRIGHT | wxBOTTOM, 10);
    }
    else {
        DataSet dados;
        dados.colunas = { { "sku", false, "SKU" }, { "nome", false, "Produto" }, { "custo_antes", true, "Custo atual" }, { "custo", true, "Custo novo" },
            { "markup_antes", true, "Markup atual (%)" }, { "markup", true, "Markup novo (%)" }, { "venda_antes", true, "Venda atual" },
            { "venda", true, "Venda nova" } };
        for (const ClassEfetivacaoCompra::Preco& preco : previa.precos) {
            dados.linhas.push_back({ preco.sku, preco.nome, FormatarNumero(preco.custo_antes, 2), FormatarNumero(preco.custo, 2),
                FormatarNumero(preco.markup_antes, 2), FormatarNumero(preco.markup, 2), FormatarNumero(preco.venda_antes, 2), FormatarNumero(preco.venda, 2) });
        }
        Grid* grid = new Grid(this);
        grid->SetMinSize(FromDIP(wxSize(860, 200)));
        grid->SetNomeArquivo(GetTitle());
        grid->SetRegistro(ClassRegistro::CaminhoUsuario(*database) + "\\Colunas\\" + NomeClasse());
        grid->SetDados(dados);
        principal->Add(new wxStaticText(this, wxID_ANY, L"Preços dos produtos:"), 0, wxLEFT | wxRIGHT, 10);
        principal->Add(grid->Janela(), 3, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
    }

    const auto listar = [&](const wxString& rotulo, const std::vector<wxString>& linhas) {
        if (linhas.empty()) {
            return;
        }
        wxString texto;
        for (const wxString& linha : linhas) {
            texto += (texto.empty() ? "- " : "\n- ") + linha;
        }
        wxStaticText* titulo = new wxStaticText(this, wxID_ANY, rotulo);
        titulo->SetFont(titulo->GetFont().Bold());
        principal->Add(titulo, 0, wxLEFT | wxRIGHT, 10);
        principal->Add(new wxTextCtrl(this, wxID_ANY, texto, wxDefaultPosition, FromDIP(wxSize(600, 90)), wxTE_MULTILINE | wxTE_READONLY), 1,
            wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
    };
    listar(L"Diferenças entre a nota e o pedido:", previa.diferencas);
    const bool pode = ClassEfetivacaoCompra(*database).PodeAceitar(previa);
    if (!pode) {
        principal->Add(new wxStaticText(this, wxID_ANY, L"A empresa exige permissão para aceitar estas diferenças, e o seu usuário não tem. Quem tem pode efetivar por aqui."), 0,
            wxLEFT | wxRIGHT | wxBOTTOM, 10);
    }
    listar(L"Atenção:", previa.avisos);

    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    wxButton* efetivar = new wxButton(this, wxID_OK, "&Efetivar");
    botoes->AddStretchSpacer();
    botoes->Add(efetivar, 0, wxRIGHT, 8);
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Cancelar"));
    principal->Add(botoes, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
    SetSizerAndFit(principal);
    CentreOnParent();
    efetivar->Enable(pode);
    if (pode) {
        efetivar->SetDefault();
        efetivar->SetFocus();
    }
}
