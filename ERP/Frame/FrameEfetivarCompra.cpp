#include "FrameEfetivarCompra.h"
#include "ClassFinanceiro.h"
#include "ClassRegistro.h"
#include "DateTextCtrl.h"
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
        wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
    parcelas(previa.parcelas), disponivel(ClassAdiantamento::Disponivel(previa.adiantamentos)), usos(previa.usos)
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

    if (disponivel.Sinal() > 0) {
        CriarUsos(principal);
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
    efetivar->Bind(wxEVT_BUTTON, [this](wxCommandEvent& event) {
        if (m_gridUsos) {
            m_gridUsos->DisableCellEditControl(); // aproveita o que esta sendo digitado
            Decimal soma;
            for (const Decimal& uso : usos) {
                soma += uso;
            }
            if (soma > disponivel) {
                wxMessageBox(wxString::Format(L"O adiantamento disponível é R$ %s, e você está usando R$ %s. Diminua o valor de uma parcela.", FormatarNumero(disponivel.Texto(2), 2),
                    FormatarNumero(soma.Texto(2), 2)), "Erro", wxOK | wxICON_ERROR, this);
                return;
            }
        }
        event.Skip();
    });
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

// ---- Adiantamento

enum { COL_VENCIMENTO, COL_VALOR, COL_USO };

void FrameEfetivarCompra::CriarUsos(wxSizer* principal)
{
    m_gridUsos = new wxGrid(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(460, 110)));
    m_gridUsos->CreateGrid(static_cast<int>(parcelas.size()), 3);
    m_gridUsos->SetColLabelValue(COL_VENCIMENTO, "Vencimento");
    m_gridUsos->SetColLabelValue(COL_VALOR, "Parcela");
    m_gridUsos->SetColLabelValue(COL_USO, "Adiantamento");
    for (const int coluna : { COL_VENCIMENTO, COL_VALOR, COL_USO }) {
        m_gridUsos->SetColSize(coluna, FromDIP(130));
    }
    m_gridUsos->SetRowLabelSize(FromDIP(50));
    m_gridUsos->DisableDragRowSize();
    wxStaticText* titulo = new wxStaticText(this, wxID_ANY, L"Adiantamento já pago ao fornecedor. Para mudar quanto vai em cada parcela, digite em cima do valor:");
    titulo->SetFont(titulo->GetFont().Bold());
    m_lblUsos = new wxStaticText(this, wxID_ANY, wxEmptyString);
    principal->Add(titulo, 0, wxLEFT | wxRIGHT, 10);
    principal->Add(m_gridUsos, 1, wxEXPAND | wxLEFT | wxRIGHT, 10);
    principal->Add(m_lblUsos, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
    for (int i = 0; i < m_gridUsos->GetNumberRows(); i++) {
        m_gridUsos->SetCellValue(i, COL_VENCIMENTO, DateTextCtrl::DataParaTexto(DateTextCtrl::DataDoJson(parcelas[i].vencimento)));
        m_gridUsos->SetCellValue(i, COL_VALOR, FormatarNumero(parcelas[i].valor.Texto(2), 2));
        for (const int coluna : { COL_VENCIMENTO, COL_VALOR }) {
            m_gridUsos->SetReadOnly(i, coluna);
        }
        for (const int coluna : { COL_VALOR, COL_USO }) {
            m_gridUsos->SetCellAlignment(i, coluna, wxALIGN_RIGHT, wxALIGN_CENTER);
        }
        MostrarUso(i);
    }
    m_gridUsos->SetGridCursor(0, COL_USO);
    m_gridUsos->Bind(wxEVT_GRID_CELL_CHANGING, &FrameEfetivarCompra::OnMudandoUso, this);
    m_gridUsos->Bind(wxEVT_GRID_CELL_CHANGED, [this](wxGridEvent& event) { MostrarUso(event.GetRow()); }); // no formato da tela
    Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent& event) { // o Esc com uma celula aberta so desiste dela
        if (event.GetKeyCode() == WXK_ESCAPE && m_gridUsos->IsCellEditControlShown()) {
            wxGridCellEditor* editor = m_gridUsos->GetCellEditor(m_gridUsos->GetGridCursorRow(), m_gridUsos->GetGridCursorCol());
            editor->Reset();
            editor->DecRef();
            m_gridUsos->DisableCellEditControl();
            return;
        }
        event.Skip();
    });
}

void FrameEfetivarCompra::MostrarUso(int linha)
{
    m_gridUsos->SetCellValue(linha, COL_USO, FormatarNumero(usos[linha].Texto(2), 2));
    Decimal soma, total;
    for (size_t i = 0; i < usos.size(); i++) {
        soma += usos[i];
        total += parcelas[i].valor;
    }
    const Decimal sobra = disponivel - soma;
    const auto dinheiro = [](const Decimal& valor) { return FormatarNumero(valor.Texto(2), 2); };
    m_lblUsos->SetLabelText(wxString::Format(sobra.Sinal() < 0 ? L"Disponível: %s     Usado agora: %s     Passa do disponível: %s     Falta pagar: %s" :
        L"Disponível: %s     Usado agora: %s     Fica para a próxima entrada: %s     Falta pagar: %s", dinheiro(disponivel), dinheiro(soma), dinheiro(sobra.Sinal() < 0 ? -sobra : sobra),
        dinheiro(total - soma)));
}

void FrameEfetivarCompra::OnMudandoUso(wxGridEvent& event)
{
    try {
        const Decimal uso = ClassFinanceiro::LerValor(event.GetString());
        if (uso > parcelas.at(event.GetRow()).valor) {
            throw ERPException(L"O adiantamento não pode passar do valor da parcela.");
        }
        usos[event.GetRow()] = uso;
    }
    catch (const ERPException& e) {
        event.Veto(); // volta o que estava
        const wxString mensagem = e.Mensagem();
        CallAfter([this, mensagem] { wxMessageBox(mensagem, "Erro", wxOK | wxICON_ERROR, this); }); // a celula ainda esta mudando
    }
}
