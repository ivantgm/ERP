#include "FramePrecoHistorico.h"
#include "ClassPreco.h"
#include "ClassRegistro.h"
#include "Util.h"
#include "Vigencia.h"

FramePrecoHistorico::FramePrecoHistorico(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& produto, const wxString& sku)
    : FrameBasico(parent, wxID_ANY, L"Histórico de preços do produto " + sku, wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER)
{
    DataSet dados;
    dados.colunas = { { "data", false, "Data" }, { "preco_custo", true, L"Preço de custo" }, { "markup", true, "Markup (%)" }, { "preco_venda", true, L"Preço de venda" },
        { "origem", false, "Mudou em" }, { "usuario", false, L"Usuário" } };
    for (const auto& linha : ClassPreco(*database).Historico(produto).linhas) {
        const wxString data = linha[0].empty() ? wxString() : DataNaTela(linha[0].Left(10).utf8_string()) + linha[0].Mid(10, 6);
        dados.linhas.push_back({ data, FormatarNumero(linha[1], 2), FormatarNumero(linha[2], 2), FormatarNumero(linha[3], 2),
            linha[4] == "E" ? L"Compra " + linha[5] : wxString("Cadastro"), linha[6] });
    }
    Grid* grid = new Grid(this);
    grid->SetMinSize(FromDIP(wxSize(760, 300)));
    grid->SetNomeArquivo(GetTitle());
    grid->SetRegistro(ClassRegistro::CaminhoUsuario(*database) + "\\Colunas\\" + NomeClasse());
    grid->SetDados(dados);
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->AddStretchSpacer();
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Fechar"));
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(grid->Janela(), 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    SetSizerAndFit(principal);
    CentreOnParent();
    grid->SetFocus();
}
