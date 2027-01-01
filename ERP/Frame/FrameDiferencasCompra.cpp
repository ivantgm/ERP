#include "FrameDiferencasCompra.h"
#include "ClassRegistro.h"
#include "ClassUsuario.h"
#include "Util.h"
#include "Vigencia.h"
#include <algorithm>

static wxString Mostrar(const Decimal& quantidade)
{
    return FormatarNumero(quantidade.Texto(0), 0);
}

FrameDiferencasCompra::FrameDiferencasCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& id, bool voltar)
    : FrameBasico(parent, wxID_ANY, L"Conferência da compra " + id, wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER | wxMAXIMIZE_BOX),
    database(database), conferencia(*database), id(id)
{
    const DataSet dados = database->Execute("SELECT situacao FROM compra WHERE id = " + database->Escapar(id));
    const bool conferida = !dados.linhas.empty() && dados.linhas[0][0] == "F";
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    wxStaticText* quem = new wxStaticText(this, wxID_ANY, wxEmptyString);
    quem->SetLabelText(conferencia.Quem(id));
    m_lblResumo = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_lblResumo->SetFont(m_lblResumo->GetFont().Bold());
    principal->Add(quem, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);
    principal->Add(m_lblResumo, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);

    m_grid = new Grid(this);
    m_grid->SetMinSize(FromDIP(wxSize(980, 300)));
    m_grid->SetNomeArquivo(GetTitle());
    m_grid->SetRegistro(ClassRegistro::CaminhoUsuario(*database) + "\\Colunas\\" + NomeClasse());
    if (conferida) {
        const bool pode = ClassUsuario(*database).Pode("efetivar_compra");
        for (wxButton* botao : { m_grid->AdicionarBotao("&Usar a contagem", wxART_TICK_MARK, [this] { Resolver("C"); }, Grid::Painel::EmCima),
                m_grid->AdicionarBotao("Ficar com a &nota", wxART_NORMAL_FILE, [this] { Resolver("N"); }, Grid::Painel::EmCima),
                m_grid->AdicionarBotao("Contar &de novo...", wxART_UNDO, [this] { ContarDeNovo(); }, Grid::Painel::EmCima),
                m_grid->AdicionarBotao("Usar as &recomendadas", wxART_TIP, [this] { UsarRecomendadas(); }, Grid::Painel::EmCima) }) {
            botao->Enable(pode);
            if (!pode) {
                botao->SetToolTip(L"Quem resolve as diferenças é quem pode efetivar as compras.");
            }
        }
    }
    principal->Add(m_grid->Janela(), 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);

    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    if (conferida && voltar) {
        wxButton* digitacao = new wxButton(this, wxID_ANY, L"&Voltar para digitação...");
        digitacao->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            try {
                Voltar();
            }
            catch (const ERPException& e) {
                wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
            }
        });
        botoes->Add(digitacao);
    }
    botoes->AddStretchSpacer();
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Fechar"));
    principal->Add(botoes, 0, wxEXPAND | wxALL, 12);
    SetSizer(principal);
    Atualizar();
    Fit();
    CentreOnParent();
    m_grid->SetFocus();
}

bool FrameDiferencasCompra::Resolvidas(void) const
{
    return std::none_of(diferencas.begin(), diferencas.end(), [](const ClassConferenciaCompra::Diferenca& diferenca) { return diferenca.solucao.empty(); });
}

void FrameDiferencasCompra::Atualizar(void)
{
    const int atual = m_grid->GetNumberRows() > 0 ? m_grid->GetGridCursorRow() : 0;
    diferencas = conferencia.Diferencas(id);
    da_linha.clear();
    DataSet dados;
    dados.colunas = { { "sku", false, "SKU" }, { "nome", false, "Produto" }, { "lote", false, "Lote" }, { "validade", false, "Validade" }, { "nota", true, "Na nota" },
        { "contado", true, "Contado" }, { "unidade", false, "UN" }, { "situacao", false, "O que aconteceu" }, { "solucao", false, L"Solução" } };
    size_t abertas = 0;
    for (size_t i = 0; i < diferencas.size(); i++) {
        const ClassConferenciaCompra::Diferenca& diferenca = diferencas[i];
        const wxString& vale = diferenca.solucao.empty() ? diferenca.recomendada : diferenca.solucao;
        wxString solucao = vale == "C" ? "Entra a contagem: " + Mostrar(diferenca.contado) : vale == "N" ? (diferenca.na_nota ? "Entra a nota: " + Mostrar(diferenca.nota) :
            wxString(L"Não entra no estoque")) : wxString("Contar de novo");
        if (diferenca.solucao.empty()) {
            solucao = "Falta resolver. Recomendado: " + solucao.Left(1).Lower() + solucao.Mid(1);
            abertas++;
        }
        for (const ClassConferenciaCompra::Linha& linha : diferenca.linhas) {
            dados.linhas.push_back({ diferenca.sku, diferenca.nome, linha.lote, linha.validade.empty() ? wxString() :
                DataNaTela(ClassConferenciaCompra::Json(linha.validade.utf8_string())), Mostrar(linha.nota), Mostrar(linha.contado), diferenca.unidade, linha.situacao, solucao });
            da_linha.push_back(i);
        }
    }
    m_grid->SetDados(dados);
    if (!dados.linhas.empty()) {
        m_grid->Marcar(atual >= 0 && atual < static_cast<int>(dados.linhas.size()) ? atual : 0);
    }
    m_lblResumo->SetLabelText(diferencas.empty() ? wxString(L"A contagem bate com a nota.") : abertas == 0 ? wxString(L"Todas as diferenças estão resolvidas.") :
        wxString::Format(abertas == 1 ? L"Falta resolver a diferença de %zu produto." : L"Falta resolver a diferença de %zu produtos.", abertas));
}

std::vector<wxString> FrameDiferencasCompra::Escolhidos(void) const
{
    std::vector<wxString> produtos;
    for (const int linha : m_grid->LinhasEscolhidas()) {
        const wxString& produto = diferencas[da_linha[linha]].produto;
        if (std::find(produtos.begin(), produtos.end(), produto) == produtos.end()) {
            produtos.push_back(produto);
        }
    }
    return produtos;
}

void FrameDiferencasCompra::Resolver(const wxString& solucao)
{
    conferencia.Resolver(id, Escolhidos(), solucao);
    Atualizar();
}

void FrameDiferencasCompra::UsarRecomendadas(void)
{
    std::vector<wxString> contagem, nota;
    size_t restam = 0;
    for (const ClassConferenciaCompra::Diferenca& diferenca : diferencas) {
        if (diferenca.solucao.empty()) {
            if (diferenca.recomendada.empty()) {
                restam++;
            }
            else {
                (diferenca.recomendada == "C" ? contagem : nota).push_back(diferenca.produto);
            }
        }
    }
    conferencia.Resolver(id, contagem, "C");
    conferencia.Resolver(id, nota, "N");
    Atualizar();
    if (restam > 0) {
        throw ERPException(L"Nos produtos que restam, sobrou mercadoria e o lote não é o da nota. O melhor é contar de novo, mas você pode usar a contagem ou ficar com a nota.");
    }
}

void FrameDiferencasCompra::ContarDeNovo(void)
{
    const std::vector<wxString> produtos = Escolhidos();
    if (produtos.empty() || wxMessageBox(wxString::Format(produtos.size() == 1 ? L"A contagem de %zu produto vai ser descartada, e a compra volta para a conferência. O resto da contagem "
            L"continua valendo.\n\nDeseja contar de novo?" : L"A contagem de %zu produtos vai ser descartada, e a compra volta para a conferência. O resto da contagem continua valendo."
            L"\n\nDeseja contar de novo?", produtos.size()), "Contar de novo", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    conferencia.ContarDeNovo(id, produtos);
    EndModal(wxID_OK);
}

void FrameDiferencasCompra::Voltar(void)
{
    if (wxMessageBox(L"A compra volta a ficar em digitação, e pode ser alterada. A contagem fica guardada, e você escolhe se quer usar quando liberar de novo.\n\nDeseja voltar?",
            L"Voltar para digitação", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) == wxYES) {
        conferencia.Voltar(id);
        EndModal(wxID_OK);
    }
}
