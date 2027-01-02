#include "FrameLigarPedido.h"
#include "Util.h"
#include "Vigencia.h"

using Json = FrameLigarPedido::Json;
using Caminho = Json::json_pointer;

enum { COL_ITEM, COL_PRODUTO, COL_QUANTIDADE, COL_PEDIDO, COL_ITEM_PEDIDO, COL_ENTREGA, COL_RECEBER, COL_LIGA, COLUNAS };

static wxString Texto(const Json& registro, const char* campo)
{
    return TextoDoJson(registro.at(Caminho(campo)));
}

static Decimal Quantidade(const Json& item)
{
    return Decimal::DoJson(item.at("quantidade_estoque"));
}

FrameLigarPedido::FrameLigarPedido(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const Json& compra)
    : FrameBasico(parent, wxID_ANY, "Ligar aos pedidos de compra", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER | wxMAXIMIZE_BOX),
    recebimento(*database), compra(compra)
{
    if (Texto(compra, "/empresa/id").empty() || Texto(compra, "/fornecedor/id").empty()) {
        throw ERPException(L"Escolha antes a empresa e o fornecedor.");
    }
    recebimento.Distribuir(this->compra, false);
    Montar();
    if (linhas.empty()) {
        throw ERPException(L"Não há nada para receber, dos produtos desta compra, nos pedidos abertos deste fornecedor.");
    }
    wxStaticText* explica = new wxStaticText(this, wxID_ANY, L"Em Ligar, digite quanto de cada item desta compra é do pedido. As quantidades estão na unidade do produto.");
    m_grid = new wxGrid(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(920, 300)));
    m_grid->CreateGrid(static_cast<int>(linhas.size()), COLUNAS);
    m_grid->SetRowLabelSize(0);
    m_grid->DisableDragRowSize();
    m_grid->SetTabBehaviour(wxGrid::Tab_Leave);
    const std::vector<std::pair<const wchar_t*, int>> titulos = { { L"Item", 50 }, { L"Produto", 300 }, { L"Nesta compra", 110 }, { L"Pedido", 70 }, { L"Item do pedido", 105 },
        { L"Entrega", 95 }, { L"Para receber", 100 }, { L"Ligar", 90 } };
    for (int i = 0; i < COLUNAS; i++) {
        m_grid->SetColLabelValue(i, titulos[i].first);
        m_grid->SetColSize(i, FromDIP(titulos[i].second));
    }
    for (int i = 0; i < m_grid->GetNumberRows(); i++) {
        for (int j = 0; j < COLUNAS; j++) {
            if (j != COL_LIGA) {
                m_grid->SetReadOnly(i, j);
                m_grid->SetCellBackgroundColour(i, j, m_grid->GetLabelBackgroundColour());
            }
            if (j != COL_PRODUTO && j != COL_ENTREGA) {
                m_grid->SetCellAlignment(i, j, wxALIGN_RIGHT, wxALIGN_CENTER);
            }
        }
    }
    m_lblResumo = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_lblResumo->SetFont(m_lblResumo->GetFont().Bold());
    wxButton* distribuir = new wxButton(this, wxID_ANY, "&Distribuir pela entrega mais antiga");
    wxButton* limpar = new wxButton(this, wxID_ANY, "&Limpar");
    wxButton* ok = new wxButton(this, wxID_OK, "&Confirmar");
    ok->SetDefault();
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->Add(distribuir, 0, wxRIGHT, 8);
    botoes->Add(limpar);
    botoes->AddStretchSpacer();
    botoes->Add(ok, 0, wxRIGHT, 8);
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Voltar"));
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(explica, 0, wxLEFT | wxRIGHT | wxTOP, 12);
    principal->Add(m_grid, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);
    principal->Add(m_lblResumo, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 12);
    Mostrar();
    SetSizerAndFit(principal);
    CentreOnParent();
    m_grid->SetGridCursor(0, COL_LIGA);
    m_grid->SetFocus();

    distribuir->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        m_grid->DisableCellEditControl();
        try {
            recebimento.Distribuir(this->compra, true);
            Montar();
            Mostrar();
        }
        catch (const ERPException& e) {
            wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        }
    });
    limpar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        m_grid->DisableCellEditControl();
        for (Linha& linha : linhas) {
            linha.liga = Decimal();
        }
        Mostrar();
    });
    m_grid->Bind(wxEVT_GRID_CELL_CHANGING, &FrameLigarPedido::OnMudando, this);
    m_grid->Bind(wxEVT_GRID_CELL_CHANGED, [this](wxGridEvent&) { Mostrar(); }); // no formato da tela
    Bind(wxEVT_CHAR_HOOK, &FrameLigarPedido::OnTecla, this);
    Bind(wxEVT_BUTTON, &FrameLigarPedido::OnOk, this, wxID_OK);
}

void FrameLigarPedido::Montar(void)
{
    const std::vector<ClassRecebimentoPedido::Item> abertos = recebimento.Abertos(compra);
    const bool primeira = linhas.empty();
    std::vector<Linha> novas;
    for (size_t i = 0; i < Itens().size(); i++) {
        const std::vector<ClassRecebimentoPedido::Ligacao> ligacoes = ClassRecebimentoPedido::Ligacoes(Itens()[i]);
        for (const ClassRecebimentoPedido::Item& aberto : abertos) {
            if (aberto.produto == Texto(Itens()[i], "/produto/id")) {
                Linha linha{ i, aberto, Decimal() };
                for (const ClassRecebimentoPedido::Ligacao& ligacao : ligacoes) {
                    linha.liga += ligacao.item == aberto.id ? ligacao.quantidade : Decimal();
                }
                novas.push_back(linha);
            }
        }
    }
    if (!primeira && novas.size() != linhas.size()) {
        throw ERPException(L"Os pedidos mudaram enquanto esta tela estava aberta. Feche e abra de novo.");
    }
    linhas = novas;
}

void FrameLigarPedido::Mostrar(void)
{
    for (int i = 0; i < static_cast<int>(linhas.size()); i++) {
        const Linha& linha = linhas[i];
        const Json& item = Itens()[linha.item];
        m_grid->SetCellValue(i, COL_ITEM, Texto(item, "/posicao"));
        m_grid->SetCellValue(i, COL_PRODUTO, Texto(item, "/produto/nome"));
        m_grid->SetCellValue(i, COL_QUANTIDADE, ClassRecebimentoPedido::Mostrar(Quantidade(item)) + " " + linha.pedido.unidade);
        m_grid->SetCellValue(i, COL_PEDIDO, linha.pedido.pedido);
        m_grid->SetCellValue(i, COL_ITEM_PEDIDO, linha.pedido.posicao);
        m_grid->SetCellValue(i, COL_ENTREGA, DataNaTela(Json(linha.pedido.entrega.utf8_string())));
        m_grid->SetCellValue(i, COL_RECEBER, ClassRecebimentoPedido::Mostrar(linha.pedido.Disponivel()));
        m_grid->SetCellValue(i, COL_LIGA, linha.liga.Sinal() > 0 ? ClassRecebimentoPedido::Mostrar(linha.liga) : wxString());
    }
    Resumir();
}

Decimal FrameLigarPedido::Ligada(size_t item) const
{
    Decimal soma;
    for (const Linha& linha : linhas) {
        soma += linha.item == item ? linha.liga : Decimal();
    }
    return soma;
}

void FrameLigarPedido::Resumir(void)
{
    size_t inteiros = 0, partes = 0, sem_pedido = 0, sem_produto = 0;
    for (size_t i = 0; i < Itens().size(); i++) {
        const Decimal ligada = Ligada(i);
        size_t& conta = Texto(Itens()[i], "/produto/id").empty() ? sem_produto : ligada.Sinal() == 0 ? sem_pedido : ligada < Quantidade(Itens()[i]) ? partes : inteiros;
        conta++;
    }
    wxString texto;
    const auto juntar = [&](size_t quantos, const wxString& um, const wxString& varios) {
        if (quantos > 0) {
            texto += (texto.empty() ? "" : "  ") + wxString::Format("%zu ", quantos) + (quantos == 1 ? um : varios);
        }
    };
    juntar(inteiros, L"item ligado por inteiro.", "itens ligados por inteiro.");
    juntar(partes, "item ligado em parte.", "itens ligados em parte.");
    juntar(sem_pedido, "item sem pedido.", "itens sem pedido.");
    juntar(sem_produto, "item ainda sem o produto, que precisa ser escolhido antes.", "itens ainda sem o produto, que precisa ser escolhido antes.");
    m_lblResumo->SetLabel(texto);
}

void FrameLigarPedido::OnMudando(wxGridEvent& event)
{
    Linha& linha = linhas.at(event.GetRow());
    const wxString digitado = wxString(event.GetString()).Strip(wxString::both);
    Decimal valor;
    wxString erro;
    if (!digitado.empty() && (!Decimal::Ler(digitado, valor) || valor.Sinal() < 0)) {
        erro = L"Digite a quantidade, ou deixe vazio para não ligar.";
    }
    else if (valor.Arredondar(3) != valor) {
        erro = L"A quantidade pode ter até 3 casas.";
    }
    else if (valor > linha.pedido.Disponivel()) {
        erro = wxString::Format(L"O pedido %s só tem %s deste produto para receber neste item.", linha.pedido.pedido, ClassRecebimentoPedido::Mostrar(linha.pedido.Disponivel()));
    }
    else if (Ligada(linha.item) - linha.liga + valor > Quantidade(Itens()[linha.item])) {
        erro = wxString::Format(L"Passa do que veio neste item da compra, que é %s. Diminua antes em outro pedido.", ClassRecebimentoPedido::Mostrar(Quantidade(Itens()[linha.item])));
    }
    if (erro.empty()) {
        linha.liga = valor;
        return;
    }
    event.Veto(); // volta o que estava
    CallAfter([this, erro] { wxMessageBox(erro, "Erro", wxOK | wxICON_ERROR, this); }); // a celula ainda esta mudando
}

// O Esc com uma celula aberta so desiste dela, e nao fecha a janela.
void FrameLigarPedido::OnTecla(wxKeyEvent& event)
{
    if (event.GetKeyCode() == WXK_ESCAPE && m_grid->IsCellEditControlShown()) {
        wxGridCellEditor* editor = m_grid->GetCellEditor(m_grid->GetGridCursorRow(), m_grid->GetGridCursorCol());
        editor->Reset();
        editor->DecRef();
        m_grid->DisableCellEditControl();
        return;
    }
    event.Skip();
}

void FrameLigarPedido::OnOk(wxCommandEvent&)
{
    m_grid->DisableCellEditControl(); // aproveita o que esta sendo digitado
    try {
        Json pronta = compra;
        for (size_t i = 0; i < Itens().size(); i++) {
            if (Texto(Itens()[i], "/produto/id").empty()) {
                continue;
            }
            std::vector<ClassRecebimentoPedido::Ligacao> ligacoes;
            for (const Linha& linha : linhas) {
                if (linha.item == i) {
                    ligacoes.push_back({ linha.pedido.id, linha.liga });
                }
            }
            recebimento.Ligar(pronta["itens"][i], ligacoes);
        }
        recebimento.Conferir(pronta);
        compra = pronta;
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        return;
    }
    EndModal(wxID_OK);
}
