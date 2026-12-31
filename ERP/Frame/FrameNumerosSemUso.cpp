#include "FrameNumerosSemUso.h"
#include "ClassRegistro.h"
#include "ClassSefaz.h"
#include "ClassUsuario.h"
#include "FrameRegistrarNumeros.h"
#include "Grid.h"

FrameNumerosSemUso::FrameNumerosSemUso(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& empresa, const wxString& nome)
    : FrameBasico(parent, wxID_ANY, L"Números sem uso", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER | wxMAXIMIZE_BOX),
    database(database), empresa(empresa), uf(ClassSefaz::LerUF(*database, empresa))
{
    m_lblAviso = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_grid = new Grid(this);
    m_grid->SetMinSize(FromDIP(wxSize(880, 300)));
    m_grid->SetNomeArquivo(L"Números sem uso");
    m_grid->SetRegistro(ClassRegistro::CaminhoUsuario(*database) + "\\Colunas\\" + NomeClasse());
    wxButton* registrar = m_grid->AdicionarBotao("&Resolver...", wxART_TICK_MARK, [this] {
        std::vector<ClassInutilizacao::Faixa> quais;
        for (const int linha : m_grid->LinhasEscolhidas()) {
            quais.push_back(faixas[linha]);
        }
        if (quais.empty()) {
            throw ERPException(L"Não há números para resolver. Para informar outros, use Digitar uma faixa.");
        }
        Registrar(quais);
    }, Grid::Painel::EmCima);
    wxButton* digitar = m_grid->AdicionarBotao("&Digitar uma faixa...", wxART_NEW, [this] { Registrar({}); }, Grid::Painel::EmCima);
    if (!ClassUsuario(*database).Pode("inutilizar_numeros")) {
        for (wxButton* botao : { registrar, digitar }) {
            botao->Enable(false);
            botao->SetToolTip(L"Seu usuário não tem a permissão para inutilizar números.");
        }
    }
    wxStaticText* titulo = new wxStaticText(this, wxID_ANY, wxEmptyString);
    titulo->SetLabelText(nome);
    titulo->SetFont(titulo->GetFont().Bold());

    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->AddStretchSpacer();
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Fechar"));
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(titulo, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(m_lblAviso, 0, wxEXPAND | wxALL, 10);
    principal->Add(m_grid->Janela(), 1, wxEXPAND | wxLEFT | wxRIGHT, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    SetSizer(principal);
    Procurar();
    Fit();
    CentreOnParent();
    m_grid->SetFocus();
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Fechar(); }, wxID_CANCEL);
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) { Fechar(); });
}

void FrameNumerosSemUso::Procurar(void)
{
    const wxBusyCursor ampulheta;
    faixas = ClassInutilizacao(*database).Procurar(empresa);
    dispensa = ClassInutilizacao::Dispensa(*database, uf); // muda se a Sefaz disser que o servico acabou
    DataSet dados;
    dados.colunas = { { "modelo", false, "Modelo" }, { "serie", true, L"Série" }, { "primeiro", true, L"Do número" }, { "ultimo", true, L"Até o número" },
        { "quantidade", true, "Quantidade" }, { "causa", false, "O que aconteceu" }, { "desde", false, "Desde" } };
    if (!dispensa) {
        dados.colunas.push_back({ "prazo", false, "Prazo na Sefaz" });
    }
    for (const ClassInutilizacao::Faixa& faixa : faixas) {
        wxDateTime desde;
        desde.ParseISODate(faixa.desde);
        std::vector<wxString> linha = { faixa.modelo == "65" ? "NFC-e" : "NF-e", faixa.serie, wxString::Format("%ld", faixa.primeiro),
            wxString::Format("%ld", faixa.ultimo), wxString::Format("%ld", faixa.ultimo - faixa.primeiro + 1), ClassInutilizacao::Nome(faixa.causa),
            desde.IsValid() ? desde.Format("%d/%m/%Y") : wxString() };
        if (!dispensa) {
            const wxDateTime prazo = ClassInutilizacao::Prazo(faixa.desde);
            linha.push_back(prazo.IsValid() ? prazo.Format("%d/%m/%Y") : wxString());
        }
        dados.linhas.push_back(linha);
    }
    m_grid->SetDados(dados);
    if (!faixas.empty()) {
        m_grid->Marcar(0);
    }
    m_lblAviso->SetLabelText(faixas.empty() ? wxString(L"Nenhum número ficou sem uso.") : dispensa ?
        wxString(L"No estado desta empresa, a Sefaz dispensa a inutilização. Registre o motivo de cada faixa, para o contador.") :
        wxString(L"No estado desta empresa, a Sefaz precisa ser avisada até o prazo. Em Resolver, o ERP envia o pedido de inutilização."));
    m_lblAviso->Wrap(FromDIP(800));
    Layout();
}

void FrameNumerosSemUso::Registrar(const std::vector<ClassInutilizacao::Faixa>& quais)
{
    if (FrameRegistrarNumeros(this, database, empresa, quais, dispensa).ShowModal() == wxID_OK) {
        registrou = true;
    }
    Procurar();
}
