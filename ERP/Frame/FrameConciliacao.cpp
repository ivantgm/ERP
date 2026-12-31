#include "FrameConciliacao.h"
#include "ClassUsuario.h"
#include "FrameBaixa.h"
#include "FrameCadastroLancamentoAvulso.h"
#include "FrameCadastroTransferenciaConta.h"
#include "FrameEscolherTitulos.h"
#include "Util.h"
#include <wx/ffile.h>
#include <wx/filedlg.h>
#include <wx/wupdlock.h>
#include <algorithm>

static wxString Dinheiro(const Decimal& valor)
{
    return FormatarNumero(valor.Texto(2), 2);
}

static wxString DataNaTela(const wxString& iso)
{
    return DateTextCtrl::DataParaTexto(DateTextCtrl::DataDoJson(iso));
}

static wxString Quantos(size_t total, const wxString& um, const wxString& varios)
{
    return wxString::Format("%zu ", total) + (total == 1 ? um : varios);
}

// Duas opcoes, e a segunda pede uma data.
class FrameOpcaoData : public FrameBasico<wxDialog>
{
public:
    FrameOpcaoData(wxWindow* parent, const wxString& titulo, const wxString& texto, const wxString& primeira, const wxString& segunda)
        : FrameBasico(parent, wxID_ANY, titulo)
    {
        m_primeira = new wxRadioButton(this, wxID_ANY, primeira, wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
        m_segunda = new wxRadioButton(this, wxID_ANY, segunda);
        m_txtData = new DateTextCtrl(this);
        m_txtData->Bind(wxEVT_TEXT, [this](wxCommandEvent& event) {
            event.Skip();
            m_segunda->SetValue(true);
        });
        wxBoxSizer* data = new wxBoxSizer(wxHORIZONTAL);
        data->Add(m_segunda, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
        data->Add(m_txtData);
        wxButton* ok = new wxButton(this, wxID_OK, "&OK");
        ok->SetDefault();
        wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
        botoes->Add(ok);
        botoes->Add(new wxButton(this, wxID_CANCEL, "&Cancelar"), 0, wxLEFT, 8);
        wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
        principal->Add(new wxStaticText(this, wxID_ANY, texto), 0, wxALL, 12);
        principal->Add(m_primeira, 0, wxLEFT | wxRIGHT, 12);
        principal->Add(data, 0, wxLEFT | wxRIGHT | wxTOP, 12);
        principal->Add(botoes, 0, wxALIGN_RIGHT | wxALL, 12);
        SetSizerAndFit(principal);
        CentreOnParent();
        m_primeira->SetFocus();
        Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            try {
                escolhida.clear();
                if (m_segunda->GetValue()) {
                    const wxDateTime dia = m_txtData->Data();
                    if (!dia.IsValid()) {
                        throw ERPException(L"Informe a data.");
                    }
                    escolhida = dia.FormatISODate();
                }
                EndModal(wxID_OK);
            }
            catch (const ERPException& e) {
                wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
                m_txtData->SetFocus();
            }
        }, wxID_OK);
    }

    const wxString& Escolhida(void) const { return escolhida; } // em ISO; vazia na primeira opcao

private:
    wxRadioButton* m_primeira;
    wxRadioButton* m_segunda;
    DateTextCtrl* m_txtData;
    wxString escolhida;
};

FrameConciliacao::FrameConciliacao(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameBasico(parent, wxID_ANY, L"Conciliação bancária"), database(database), financeiro(*database), conciliacao(*database)
{
    SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE));
    m_choConta = new wxChoice(this, wxID_ANY);
    m_choConta->SetMinSize(FromDIP(wxSize(220, -1)));
    for (const auto& linha : database->Execute("SELECT id, nome, ativo FROM conta_corrente WHERE u_delete IS NULL ORDER BY ativo DESC, nome").linhas) {
        contas.push_back(linha[0]);
        m_choConta->Append(linha[1] + (linha[2] == "1" ? "" : " (inativa)"));
    }
    if (contas.empty()) {
        throw ERPException(L"Cadastre antes uma conta corrente, em Cadastros > Financeiro.");
    }
    m_txtDe = new DateTextCtrl(this);
    m_txtAte = new DateTextCtrl(this);
    m_txtAte->SetData(wxDateTime::Today()); // o que ainda vai cair na conta nao esta no banco
    m_choMostrar = new wxChoice(this, wxID_ANY);
    for (const wchar_t* opcao : { L"A conciliar", L"Conciliados", L"Ignoradas" }) { // na ordem de Situacao
        m_choMostrar->Append(opcao);
    }
    m_choMostrar->SetSelection(0);
    m_chkSomar = new wxCheckBox(this, wxID_ANY, "&Juntar juros, desconto e tarifa");
    m_chkSomar->SetValue(true);
    wxButton* atualizar = new wxButton(this, wxID_ANY, "Atuali&zar");

    m_split = new wxSplitterWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxSP_LIVE_UPDATE | wxSP_3D);
    m_split->SetMinimumPaneSize(FromDIP(120));
    m_split->SetSashGravity(0.5);
    const auto painel = [this](wxPanel*& caixa, wxStaticText*& rotulo, Grid*& grid) {
        caixa = new wxPanel(m_split);
        rotulo = new wxStaticText(caixa, wxID_ANY, wxEmptyString);
        rotulo->SetFont(rotulo->GetFont().Bold());
        grid = new Grid(caixa);
        wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
        sizer->Add(rotulo, 0, wxEXPAND | wxTOP | wxBOTTOM, FromDIP(4));
        sizer->Add(grid->Janela(), 1, wxEXPAND);
        caixa->SetSizer(sizer);
    };
    painel(m_painelBanco, m_lblBanco, m_gridBanco);
    painel(m_painelSistema, m_lblSistema, m_gridSistema);
    m_gridBanco->SetRegistro("Conciliacao\\Banco");
    m_gridSistema->SetRegistro("Conciliacao\\Sistema");
    m_gridSistema->SetNomeArquivo("Conciliacao");
    for (const Grid::Botao botao : { Grid::Botao::SalvarTXT, Grid::Botao::Copiar, Grid::Botao::Colunas }) {
        m_gridBanco->MostrarBotao(botao, false); // os atalhos sao os da outra
    }
    const auto botao = [](Grid* grid, const wxString& rotulo, std::function<void(void)> funcao) {
        return grid->AdicionarBotao(rotulo, wxEmptyString, funcao, Grid::Painel::EmCima);
    };
    botao(m_gridBanco, "&Importar OFX...", [this] { Importar(); });
    botoes_a_conciliar = { botao(m_gridBanco, L"Aceitar &sugestões...", [this] { AceitarSugestoes(); }),
        botao(m_gridBanco, L"Lançar pelas &regras...", [this] { LancarPelasRegras(); }), botao(m_gridBanco, "Baixar co&nta...", [this] { BaixarConta(); }),
        botao(m_gridBanco, L"Lançar a&vulso...", [this] { Lancar(false); }), botao(m_gridBanco, L"Trans&ferência...", [this] { Lancar(true); }),
        m_btnMais = botao(m_gridBanco, "&Mais...", [this] { MostrarMais(); }), botao(m_gridSistema, "&Conciliar", [this] { Conciliar(); }),
        botao(m_gridSistema, "Conciliar sem o &extrato...", [this] { ConciliarSemExtrato(); }) };
    m_btnVoltar = botao(m_gridBanco, "Deixar de i&gnorar", [this] {
        conciliacao.Ignorar(IdsDoBanco(), false);
        Atualizar();
    });
    m_btnDesfazer = botao(m_gridSistema, L"&Desfazer a conciliação", [this] { Desfazer(); });
    m_split->SplitHorizontally(m_painelBanco, m_painelSistema);

    m_lblEscolhidos = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_lblEscolhidos->SetMinSize(wxSize(-1, GetCharHeight())); // vazio, guarda o lugar dele
    m_lblSaldos = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_txtSaldo = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(120, -1)), wxTE_RIGHT);
    m_lblDiferenca = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_lblFechada = new wxStaticText(this, wxID_ANY, wxEmptyString);
    wxButton* fechar = new wxButton(this, wxID_ANY, L"Fechar &até esta data...");
    wxButton* reabrir = new wxButton(this, wxID_ANY, "Rea&brir...");
    m_btnFecharTela = new wxButton(this, wxID_ANY, "Fec&har");

    wxBoxSizer* cima = new wxBoxSizer(wxHORIZONTAL);
    for (const auto& campo : std::vector<std::pair<wxString, wxWindow*>>{ { "Conta corrente:", m_choConta }, { "De:", m_txtDe }, { L"Até:", m_txtAte },
        { "Mostrar:", m_choMostrar } }) {
        cima->Add(new wxStaticText(this, wxID_ANY, campo.first), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
        cima->Add(campo.second, campo.second == m_choConta ? 1 : 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
    }
    cima->Add(m_chkSomar, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
    cima->Add(atualizar, 0, wxALIGN_CENTER_VERTICAL);
    wxBoxSizer* saldos = new wxBoxSizer(wxHORIZONTAL);
    // O campo fica sempre no mesmo lugar: no Windows, a borda dele continuava na tela onde ele estava antes.
    saldos->Add(new wxStaticText(this, wxID_ANY, "Saldo no banco:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    saldos->Add(m_txtSaldo, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
    saldos->Add(m_lblDiferenca, 1, wxALIGN_CENTER_VERTICAL);
    wxBoxSizer* baixo = new wxBoxSizer(wxHORIZONTAL);
    baixo->Add(m_lblFechada, 1, wxALIGN_CENTER_VERTICAL);
    baixo->Add(fechar, 0, wxLEFT, 8);
    baixo->Add(reabrir, 0, wxLEFT, 8);
    baixo->Add(m_btnFecharTela, 0, wxLEFT, 24);
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(cima, 0, wxEXPAND | wxALL, 10);
    principal->Add(m_split, 1, wxEXPAND | wxLEFT | wxRIGHT, 10);
    principal->Add(m_lblEscolhidos, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(m_lblSaldos, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(saldos, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(baixo, 0, wxEXPAND | wxALL, 10);
    SetSizer(principal);
    SetMinSize(FromDIP(wxSize(1100, 560)));
    SetSize(FromDIP(wxSize(1270, 720)));
    CentreOnParent();
    MostrarBotoes();
    MostrarSaldos();
    m_lblBanco->SetLabel("No extrato do banco. Escolha antes a conta corrente.");
    m_lblSistema->SetLabel("No sistema");
    m_choConta->SetFocus();

    const auto recarregar = [this](wxCommandEvent&) {
        if (m_choConta->GetSelection() != wxNOT_FOUND) {
            Executar([this] { Atualizar(); });
        }
    };
    m_choConta->Bind(wxEVT_CHOICE, recarregar);
    m_chkSomar->Bind(wxEVT_CHECKBOX, recarregar);
    m_choMostrar->Bind(wxEVT_CHOICE, recarregar);
    atualizar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Executar([this] { Atualizar(); }); });
    for (DateTextCtrl* data : { m_txtDe, m_txtAte }) {
        data->Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent& event) {
            if (event.GetKeyCode() == WXK_RETURN || event.GetKeyCode() == WXK_NUMPAD_ENTER) {
                Executar([this] { Atualizar(); });
                return;
            }
            event.Skip();
        });
    }
    m_gridBanco->Bind(wxEVT_GRID_SELECT_CELL, [this](wxGridEvent& event) {
        event.Skip();
        if (!escolhendo) {
            CallAfter([this] { MostrarPar(); }); // o cursor ainda nao mudou
        }
    });
    m_gridSistema->Bind(wxEVT_GRID_SELECT_CELL, [this](wxGridEvent& event) {
        event.Skip();
        sem_par = sem_par && escolhendo;
        CallAfter([this] { MostrarEscolhidos(); });
    });
    for (Grid* grid : { m_gridBanco, m_gridSistema }) {
        grid->Bind(wxEVT_GRID_RANGE_SELECTED, [this, grid](wxGridRangeSelectEvent& event) {
            event.Skip();
            sem_par = sem_par && (escolhendo || grid == m_gridBanco);
            CallAfter([this] { MostrarEscolhidos(); });
        });
    }
    m_txtSaldo->Bind(wxEVT_TEXT, [this](wxCommandEvent& event) {
        event.Skip();
        MostrarDiferenca();
    });
    fechar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Executar([this] { FecharPeriodo(); }); });
    reabrir->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Executar([this] { Reabrir(); }); });
    m_btnFecharTela->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); });
}

void FrameConciliacao::Executar(const std::function<void(void)>& acao)
{
    try {
        acao();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}

bool FrameConciliacao::Perguntar(const wxString& pergunta)
{
    return wxMessageBox(pergunta, L"Confirmação", wxYES_NO | wxICON_QUESTION, this) == wxYES;
}

wxString FrameConciliacao::Conta(void) const
{
    if (m_choConta->GetSelection() == wxNOT_FOUND) {
        throw ERPException(L"Escolha antes a conta corrente.");
    }
    return contas[m_choConta->GetSelection()];
}

wxString FrameConciliacao::Data(const DateTextCtrl* campo)
{
    const wxDateTime data = campo->Data();
    return data.IsValid() ? data.FormatISODate() : wxString();
}

Decimal FrameConciliacao::LerSaldo(const wxString& texto)
{
    const wxString limpo = texto.Strip(wxString::both);
    return limpo.StartsWith("-") ? -ClassFinanceiro::LerValor(limpo.Mid(1)) : ClassFinanceiro::LerValor(limpo);
}

// ---- O que esta na tela

void FrameConciliacao::Atualizar(void)
{
    const wxString conta = Conta(), de = Data(m_txtDe), ate = Data(m_txtAte);
    if (!de.empty() && !ate.empty() && de > ate) {
        throw ERPException(L"O começo do período é depois do fim.");
    }
    const wxBusyCursor ampulheta;
    const ClassConciliacao::Situacao situacao = Situacao();
    const bool conciliados = situacao == ClassConciliacao::Situacao::Conciliados;
    const std::vector<ClassConciliacao::Linha> lidas = conciliacao.Linhas(conta, situacao, de, ate);
    movimentos = situacao == ClassConciliacao::Situacao::Ignoradas ? std::vector<ClassConciliacao::Movimento>() :
        conciliacao.Movimentos(conta, conciliados, de, ate, m_chkSomar->GetValue());
    linhas = lidas; // se uma leitura falhar, as tabelas continuam com o que tinham
    pares.clear();
    if (conciliados) {
        std::map<wxString, size_t> posicoes;
        for (size_t i = 0; i < linhas.size(); i++) {
            posicoes[linhas[i].id] = i;
        }
        for (size_t i = 0; i < movimentos.size(); i++) {
            const auto linha = posicoes.find(movimentos[i].linha);
            if (linha != posicoes.end()) {
                pares[linha->second].push_back(i);
            }
        }
    }
    else {
        pares = ClassConciliacao::Sugerir(linhas, movimentos);
    }

    DataSet banco;
    banco.colunas = { { "data", false, "Data" }, { "valor", true, "Valor" }, { "historico", false, L"Histórico" }, { "documento", false, "Documento" },
        { "par", false, conciliados ? L"Conciliado com" : L"Sugestão" }, { "regra", false, "Regra" } };
    for (size_t i = 0; i < linhas.size(); i++) {
        const ClassConciliacao::Linha& linha = linhas[i];
        wxString texto;
        const auto par = pares.find(i);
        if (par != pares.end()) {
            const ClassConciliacao::Movimento& movimento = movimentos[par->second[0]];
            texto = par->second.size() > 1 ? Quantos(par->second.size(), "", L"lançamentos") : movimento.tipo + " " + movimento.ids[0];
            texto += movimento.quem.empty() ? wxString() : " - " + movimento.quem;
        }
        banco.linhas.push_back({ DataNaTela(linha.data), Dinheiro(linha.valor), linha.historico, linha.documento, texto, linha.regra });
    }
    DataSet sistema;
    sistema.colunas = { { "id", true, L"Código" }, { "data", false, "Data" }, { "valor", true, "Valor" }, { "tipo", false, "Tipo" },
        { "quem", false, "Pessoa ou conta" }, { "historico", false, L"Histórico" }, { "documento", false, "Documento" }, { "conciliacao", false, "No banco em" } };
    for (const ClassConciliacao::Movimento& movimento : movimentos) {
        sistema.linhas.push_back({ movimento.ids[0], DataNaTela(movimento.data), Dinheiro(movimento.valor), movimento.tipo, movimento.quem,
            movimento.historico, movimento.documento, movimento.conciliacao.empty() ? wxString() : DataNaTela(movimento.conciliacao) });
    }

    const wxWindowUpdateLocker bloqueio(this);
    const int cursor = m_gridBanco->GetGridCursorRow();
    escolhendo = true;
    m_gridBanco->SetDados(banco);
    m_gridSistema->SetDados(sistema);
    if (!linhas.empty()) {
        m_gridBanco->Marcar(std::min(std::max(cursor, 0), static_cast<int>(linhas.size()) - 1));
    }
    escolhendo = false;
    const auto total = [](size_t quantos) {
        return quantos >= static_cast<size_t>(ClassConciliacao::MAXIMO) ? wxString::Format(L"mostrando só os primeiros %zu, use o período", quantos) :
            wxString::Format("%zu", quantos);
    };
    m_lblBanco->SetLabel("No extrato do banco (" + total(linhas.size()) + ")");
    m_lblSistema->SetLabel("No sistema (" + total(movimentos.size()) + ")");
    MostrarBotoes();
    MostrarSaldos();
    MostrarPar();
}

void FrameConciliacao::MostrarBotoes(void)
{
    const ClassConciliacao::Situacao situacao = Situacao();
    for (wxButton* botao : botoes_a_conciliar) {
        for (Grid* grid : { m_gridBanco, m_gridSistema }) {
            if (grid->Janela()->IsDescendant(botao)) {
                grid->MostrarBotao(botao, situacao == ClassConciliacao::Situacao::AConciliar);
            }
        }
    }
    m_gridBanco->MostrarBotao(m_btnVoltar, situacao == ClassConciliacao::Situacao::Ignoradas);
    m_gridSistema->MostrarBotao(m_btnDesfazer, situacao == ClassConciliacao::Situacao::Conciliados);
    if (situacao == ClassConciliacao::Situacao::Ignoradas) {
        m_split->Unsplit();
    }
    else if (!m_split->IsSplit()) {
        m_painelSistema->Show();
        m_split->SplitHorizontally(m_painelBanco, m_painelSistema);
    }
}

void FrameConciliacao::MostrarSaldos(void)
{
    if (m_choConta->GetSelection() == wxNOT_FOUND) {
        m_lblSaldos->SetLabel("Os saldos aparecem depois de escolher a conta corrente.");
        return;
    }
    const wxString conta = Conta(), ate = Data(m_txtAte);
    const ClassFinanceiro::SaldoInicial banco = conciliacao.SaldoDoBanco(conta, ate);
    m_lblSaldos->SetLabel(wxString::Format(L"%s     Saldo no sistema: %s     Conciliado: %s%s",
        ate.empty() ? wxString(L"Hoje e depois") : L"Até " + DataNaTela(ate), Dinheiro(financeiro.Resumir(conta, wxEmptyString, ate).Final()),
        Dinheiro(conciliacao.SaldoConciliado(conta, ate)), banco.data.empty() || banco.data == ate ? wxString() :
            L"     Último saldo informado pelo banco: " + DataNaTela(banco.data)));
    m_txtSaldo->ChangeValue(banco.data.empty() ? wxString() : Dinheiro(banco.valor));
    const wxString fechada = financeiro.FechadaAte(conta);
    m_lblFechada->SetLabel(fechada.empty() ? wxString(L"Nenhum período fechado.") : L"Conta fechada até " + DataNaTela(fechada) + ".");
    MostrarDiferenca();
}

void FrameConciliacao::MostrarDiferenca(void)
{
    wxString texto;
    try {
        if (!m_txtSaldo->IsEmpty()) {
            const Decimal diferenca = conciliacao.SaldoConciliado(Conta(), Data(m_txtAte)) - LerSaldo(m_txtSaldo->GetValue());
            texto = diferenca.Sinal() == 0 ? wxString("Confere com o conciliado.") : L"Diferença: " + Dinheiro(diferenca);
        }
    }
    catch (const ERPException&) {
        // Ainda esta digitando.
    }
    m_lblDiferenca->SetLabel(texto);
    Layout();
}

void FrameConciliacao::MostrarPar(void)
{
    const int linha = m_gridBanco->GetGridCursorRow();
    const auto par = linha < 0 ? pares.end() : pares.find(static_cast<size_t>(linha));
    escolhendo = true;
    m_gridSistema->ClearSelection();
    sem_par = par == pares.end();
    if (!sem_par) {
        m_gridSistema->Marcar(static_cast<int>(par->second[0]));
        for (const size_t movimento : par->second) {
            m_gridSistema->SelectRow(static_cast<int>(movimento), true);
        }
    }
    escolhendo = false;
    MostrarEscolhidos();
}

void FrameConciliacao::MostrarEscolhidos(void)
{
    Decimal banco, sistema;
    size_t quantos = 0;
    for (const int linha : m_gridBanco->LinhasEscolhidas()) {
        banco += linhas[linha].valor;
        quantos++;
    }
    const std::vector<size_t> escolhidos = MovimentosEscolhidos();
    for (const size_t movimento : escolhidos) {
        sistema += movimentos[movimento].valor;
    }
    wxString texto;
    if (quantos > 0 || !escolhidos.empty()) {
        texto = wxString::Format(L"Escolhidos: %s no banco, %s; %s no sistema, %s.", Quantos(quantos, "linha", "linhas"), Dinheiro(banco),
            Quantos(escolhidos.size(), L"lançamento", L"lançamentos"), Dinheiro(sistema));
        if (quantos > 0 && !escolhidos.empty()) {
            texto += banco == sistema ? wxString(" Os valores conferem.") : L" Diferença: " + Dinheiro(sistema - banco) + ".";
        }
    }
    m_lblEscolhidos->SetLabel(texto);
    Layout(); // o rotulo muda de tamanho sozinho, e ficaria por cima do que esta ao lado
}

// ---- Os escolhidos

std::vector<size_t> FrameConciliacao::MovimentosEscolhidos(void) const
{
    std::vector<size_t> escolhidos;
    if (!sem_par) {
        for (const int linha : m_gridSistema->LinhasEscolhidas()) {
            escolhidos.push_back(static_cast<size_t>(linha));
        }
    }
    return escolhidos;
}

std::vector<wxString> FrameConciliacao::IdsEscolhidos(void) const
{
    std::vector<wxString> ids;
    for (const size_t movimento : MovimentosEscolhidos()) {
        ids.insert(ids.end(), movimentos[movimento].ids.begin(), movimentos[movimento].ids.end());
    }
    if (ids.empty()) {
        throw ERPException(L"Escolha antes um ou mais lançamentos na tabela do sistema.");
    }
    return ids;
}

std::vector<wxString> FrameConciliacao::IdsDoBanco(void) const
{
    std::vector<wxString> ids;
    for (const int linha : m_gridBanco->LinhasEscolhidas()) {
        ids.push_back(linhas[linha].id);
    }
    if (ids.empty()) {
        throw ERPException(L"Escolha antes uma linha na tabela do banco.");
    }
    return ids;
}

ClassConciliacao::Linha FrameConciliacao::UmaDoBanco(void) const
{
    if (IdsDoBanco().size() > 1) {
        throw ERPException(L"Escolha uma linha do banco de cada vez.");
    }
    return linhas[m_gridBanco->LinhasEscolhidas()[0]];
}

void FrameConciliacao::ConferirPermissao(const char* permissao, const wxString& nome) const
{
    if (!ClassUsuario(*database).Pode(permissao)) {
        throw ERPException(wxString::Format(L"Seu usuário não tem acesso a %s.", nome));
    }
}

// ---- Botoes da tabela do banco

void FrameConciliacao::Importar(void)
{
    const wxString conta = Conta();
    wxFileDialog dialogo(this, L"Importar o extrato do banco", wxEmptyString, wxEmptyString, "Extrato OFX (*.ofx)|*.ofx;*.OFX|Todos os arquivos|*",
        wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (dialogo.ShowModal() != wxID_OK) {
        return;
    }
    std::string conteudo;
    {
        const wxLogNull silencio; // quem avisa e a excecao
        wxFFile arquivo(dialogo.GetPath(), "rb");
        const wxFileOffset tamanho = arquivo.IsOpened() ? arquivo.Length() : -1;
        if (tamanho < 0 || tamanho > 32 * 1024 * 1024) {
            throw ERPException(tamanho < 0 ? L"Não foi possível abrir o arquivo." : L"O arquivo é grande demais para ser um extrato.");
        }
        conteudo.resize(static_cast<size_t>(tamanho));
        if (arquivo.Read(&conteudo[0], conteudo.size()) != conteudo.size()) {
            throw ERPException(L"Não foi possível ler o arquivo.");
        }
    }
    const std::vector<ExtratoOFX> extratos = LerOFX(conteudo);
    const auto desta = std::find_if(extratos.begin(), extratos.end(), [&](const ExtratoOFX& extrato) { return conciliacao.AvisoDaConta(conta, extrato).empty(); });
    if (desta == extratos.end()) {
        if (extratos.size() > 1) {
            throw ERPException(wxString::Format(L"O arquivo tem o extrato de %zu contas, e nenhuma é a que está na tela.", extratos.size()));
        }
        if (!Perguntar(conciliacao.AvisoDaConta(conta, extratos[0]) + L"\n\nDeseja importar assim mesmo?")) {
            return;
        }
    }
    ClassConciliacao::Importacao total;
    {
        const wxBusyCursor ampulheta;
        total = conciliacao.Importar(conta, desta == extratos.end() ? extratos[0] : *desta);
    }
    m_choMostrar->SetSelection(0);
    Atualizar();
    wxString resumo = total.novas == 0 ? wxString(L"Nenhuma linha nova.") : total.novas == 1 ? wxString("1 linha nova.") :
        wxString::Format("%d linhas novas.", total.novas);
    if (total.ignoradas > 0) {
        resumo += wxString::Format(L"\nIgnoradas por uma regra: %d.", total.ignoradas);
    }
    if (total.repetidas > 0) {
        resumo += wxString::Format(L"\nJá tinham sido importadas: %d.", total.repetidas);
    }
    if (total.fora > 0) {
        resumo += wxString::Format(L"\nDeixadas de fora, por serem de antes do saldo inicial ou de um período fechado: %d.", total.fora);
    }
    wxMessageBox(resumo, "Importar OFX", wxOK | wxICON_INFORMATION, this);
}

void FrameConciliacao::AceitarSugestoes(void)
{
    std::vector<int> escolhidas = m_gridBanco->LinhasEscolhidas();
    const bool todas = escolhidas.size() < 2;
    std::vector<std::pair<ClassConciliacao::Linha, std::vector<wxString>>> aceitas;
    int depois = 0;
    for (const auto& par : pares) {
        if (!todas && std::find(escolhidas.begin(), escolhidas.end(), static_cast<int>(par.first)) == escolhidas.end()) {
            continue;
        }
        std::vector<wxString> ids;
        for (const size_t movimento : par.second) {
            ids.insert(ids.end(), movimentos[movimento].ids.begin(), movimentos[movimento].ids.end());
        }
        depois += conciliacao.PagosDepois(linhas[par.first], ids) > 0;
        aceitas.push_back({ linhas[par.first], ids });
    }
    if (aceitas.empty()) {
        throw ERPException(todas ? L"Nenhuma linha do banco tem uma sugestão." : L"Nenhuma das linhas escolhidas tem uma sugestão.");
    }
    wxString pergunta = wxString::Format(todas ? L"Conciliar %s da tela com os lançamentos sugeridos?" : L"Conciliar %s com os lançamentos sugeridos?",
        Quantos(aceitas.size(), "linha", "linhas"));
    if (depois > 0) {
        pergunta += wxString::Format(L"\n\nEm %d, a data do lançamento é depois da do banco, e vai passar a ser a do banco.", depois);
    }
    if (!Perguntar(pergunta)) {
        return;
    }
    wxString falhas;
    {
        const wxBusyCursor ampulheta;
        for (const auto& aceita : aceitas) { // uma falha nao impede as outras
            try {
                conciliacao.Conciliar(aceita.first.id, aceita.second, true);
            }
            catch (const ERPException& e) {
                falhas += "\n\n" + DataNaTela(aceita.first.data) + ", " + Dinheiro(aceita.first.valor) + ": " + e.Mensagem();
            }
        }
    }
    Atualizar();
    if (!falhas.empty()) {
        throw ERPException(L"Estas linhas não foram conciliadas:" + falhas.Left(1500));
    }
}

void FrameConciliacao::LancarPelasRegras(void)
{
    ConferirPermissao("lancamentos_avulsos", L"Lançamentos avulsos");
    const std::vector<int> escolhidas = m_gridBanco->LinhasEscolhidas();
    const bool todas = escolhidas.size() < 2;
    std::vector<wxString> ids;
    Decimal soma;
    for (size_t i = 0; i < linhas.size(); i++) {
        // Se ja ha um lancamento parecido, lancar outro repetiria.
        if (!linhas[i].regra.empty() && pares.count(i) == 0 &&
            (todas || std::find(escolhidas.begin(), escolhidas.end(), static_cast<int>(i)) != escolhidas.end())) {
            ids.push_back(linhas[i].id);
            soma += linhas[i].valor;
        }
    }
    if (ids.empty()) {
        throw ERPException(L"Nenhuma linha sem sugestão tem uma regra. As regras ficam em Cadastros > Financeiro > Regras do extrato.");
    }
    if (Perguntar(wxString::Format(L"Incluir um lançamento avulso já conciliado para cada linha com uma regra e sem sugestão?\n\n%s, no total de %s.",
        Quantos(ids.size(), "linha", "linhas"), Dinheiro(soma)))) {
        conciliacao.LancarPelasRegras(ids);
        Atualizar();
    }
}

void FrameConciliacao::BaixarConta(void)
{
    const ClassConciliacao::Linha linha = UmaDoBanco();
    const bool pagar = linha.valor.Sinal() < 0;
    ConferirPermissao(pagar ? "pagar_contas" : "receber_contas", pagar ? "Pagar contas" : "Receber contas");
    FrameEscolherTitulos escolher(this, pagar, database);
    escolher.SetTitle(wxString::Format(pagar ? L"Contas a pagar que saíram em %s, no total de %s" : L"Contas a receber que entraram em %s, no total de %s",
        DataNaTela(linha.data), Dinheiro(pagar ? -linha.valor : linha.valor)));
    if (escolher.ShowModalTodos() == wxID_OK && FrameBaixa(this, database, pagar, escolher.Ids(), linha).ShowModal() == wxID_OK) {
        Atualizar();
    }
}

void FrameConciliacao::Lancar(bool transferencia)
{
    const ClassConciliacao::Linha linha = UmaDoBanco();
    FrameCadastroMovimento* cadastro;
    if (transferencia) {
        ConferirPermissao("transferencias_contas", L"Transferências entre contas");
        cadastro = new FrameCadastroTransferenciaConta(this, database);
    }
    else {
        ConferirPermissao("lancamentos_avulsos", L"Lançamentos avulsos");
        cadastro = new FrameCadastroLancamentoAvulso(this, database);
    }
    cadastro->SetLinhaDoBanco(linha);
    if (!cadastro->ShowModalNovo().empty()) {
        Atualizar();
    }
}

void FrameConciliacao::MostrarMais(void)
{
    const std::vector<wxString> ids = IdsDoBanco(); // avisa antes do menu
    enum { Ignorar = 1, Excluir };
    wxMenu menu;
    menu.Append(Ignorar, L"&Ignorar estas linhas");
    menu.Append(Excluir, "&Excluir estas linhas...");
    switch (GetPopupMenuSelectionFromUser(menu, ScreenToClient(m_btnMais->ClientToScreen(wxPoint(0, m_btnMais->GetSize().y))))) {
    case Ignorar:
        conciliacao.Ignorar(ids, true);
        Atualizar();
        break;
    case Excluir:
        if (Perguntar(wxString::Format(L"Excluir %s do extrato? Se o arquivo for importado de novo, elas voltam.", Quantos(ids.size(), "linha", "linhas")))) {
            conciliacao.ExcluirLinhas(ids);
            Atualizar();
        }
        break;
    }
}

// ---- Botoes da tabela do sistema

void FrameConciliacao::Conciliar(void)
{
    const ClassConciliacao::Linha linha = UmaDoBanco();
    const std::vector<wxString> ids = IdsEscolhidos();
    const bool depois = conciliacao.PagosDepois(linha, ids) > 0;
    if (depois && !Perguntar(wxString::Format(L"No sistema, a data é depois de %s, quando o banco mostra o valor.\n\nMudar a data para a do banco e conciliar?",
        DataNaTela(linha.data)))) {
        return;
    }
    conciliacao.Conciliar(linha.id, ids, depois);
    Atualizar();
}

void FrameConciliacao::ConciliarSemExtrato(void)
{
    const std::vector<wxString> ids = IdsEscolhidos();
    FrameOpcaoData dialogo(this, "Conciliar sem o extrato", wxString::Format(L"%s sem uma linha do arquivo OFX. Em que dia apareceu no banco?",
        Quantos(MovimentosEscolhidos().size(), L"lançamento", L"lançamentos")), L"Na &data de cada lançamento", "&Neste dia:");
    if (dialogo.ShowModal() == wxID_OK) {
        conciliacao.ConciliarSemExtrato(ids, dialogo.Escolhida());
        Atualizar();
    }
}

void FrameConciliacao::Desfazer(void)
{
    const std::vector<wxString> ids = IdsEscolhidos();
    if (Perguntar(wxString::Format(L"Desfazer a conciliação de %s?\n\nOs que foram conciliados com a mesma linha do banco voltam juntos.",
        Quantos(MovimentosEscolhidos().size(), L"lançamento", L"lançamentos")))) {
        conciliacao.Desfazer(ids);
        Atualizar();
    }
}

// ---- Periodo fechado

void FrameConciliacao::FecharPeriodo(void)
{
    const wxString conta = Conta(), ate = Data(m_txtAte);
    if (ate.empty()) {
        throw ERPException(L"Informe em Até o último dia que vai ser fechado.");
    }
    if (m_txtSaldo->IsEmpty()) {
        m_txtSaldo->SetFocus();
        throw ERPException(wxString::Format(L"Informe o saldo do banco no fim do dia %s.", DataNaTela(ate)));
    }
    const Decimal saldo = LerSaldo(m_txtSaldo->GetValue());
    const int pendentes = conciliacao.Pendentes(conta, ate);
    wxString pergunta = wxString::Format(L"Fechar esta conta até %s, com o saldo de %s?\n\nDepois disso, os lançamentos até esse dia não podem mudar.",
        DataNaTela(ate), Dinheiro(saldo));
    if (pendentes > 0) {
        pergunta += pendentes == 1 ? wxString(L"\n\nAtenção: 1 lançamento até esse dia ainda não apareceu no banco. Ele pode ser conciliado depois, em um dia seguinte.") :
            wxString::Format(L"\n\nAtenção: %d lançamentos até esse dia ainda não apareceram no banco. Eles podem ser conciliados depois, em um dia seguinte.", pendentes);
    }
    if (Perguntar(pergunta)) {
        conciliacao.Fechar(conta, ate, saldo);
        Atualizar();
    }
}

void FrameConciliacao::Reabrir(void)
{
    ConferirPermissao("reabrir_conta", L"Reabrir período fechado");
    const wxString conta = Conta(), fechada = financeiro.FechadaAte(conta);
    if (fechada.empty()) {
        throw ERPException(L"Esta conta não está fechada.");
    }
    FrameOpcaoData dialogo(this, L"Reabrir período", wxString::Format(L"A conta está fechada até %s.", DataNaTela(fechada)), "Reabrir &tudo",
        L"&Deixar fechada até:");
    if (dialogo.ShowModal() == wxID_OK) {
        conciliacao.Reabrir(conta, dialogo.Escolhida());
        Atualizar();
    }
}
