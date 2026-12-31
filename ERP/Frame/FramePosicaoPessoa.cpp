#include "FramePosicaoPessoa.h"
#include "FrameLancamentos.h"
#include "Util.h"
#include <wx/tokenzr.h>

FramePosicaoPessoa::FramePosicaoPessoa(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FramePesquisa(parent, "pessoa", database), consulta(*database)
{
    SetTitle(L"Posição por pessoa");
    SetRotuloEscolher(L"&Ver lançamentos...");
    FindWindow(wxID_CANCEL)->SetLabel("&Fechar");
    Tabela()->SetNomeArquivo(L"Posição por pessoa");
    AdicionarFiltro(new wxStaticText(this, wxID_ANY, "Mostrar:"));
    m_choMostrar = new wxChoice(this, wxID_ANY);
    for (const wxChar* opcao : { L"Com contas em aberto", L"Com contas vencidas", L"Todas com movimento" }) { // na ordem de Mostrar
        m_choMostrar->Append(opcao);
    }
    m_choMostrar->SetSelection(0);
    AdicionarFiltro(m_choMostrar);
    AdicionarFiltro(new wxStaticText(this, wxID_ANY, "Empresa:"));
    m_choEmpresa = new EmpresaChoice(this, *database);
    AdicionarFiltro(m_choEmpresa);
    AdicionarFiltro(new wxStaticText(this, wxID_ANY, "Recebido e pago"));
    AdicionarPeriodo();
    const wxDateTime hoje = wxDateTime::Today();
    SetPeriodo(wxDateTime(1, wxDateTime::Jan, hoje.GetYear()), hoje);
    m_lblResumo = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_lblResumo->SetFont(m_lblResumo->GetFont().Bold());
    GetSizer()->Insert(2, m_lblResumo, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10); // entre os filtros e a tabela

    m_choEmpresa->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { Repetir(); });
    m_choMostrar->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { Repetir(); });
    // Um dialogo aberto sem ShowModal() so se esconderia.
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); }, wxID_CANCEL);
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) { Destroy(); });
    SetSize(FromDIP(wxSize(1140, 600)));
    CentreOnParent();
    Preparar();
}

std::vector<DataSet::Coluna> FramePosicaoPessoa::Colunas(void) const
{
    return { { "id", true, L"Código" }, { "nome", false, "Pessoa" }, { "receber_vencido", true, "A receber, vencido" }, { "receber", true, "A receber, a vencer" },
        { "pagar_vencido", true, "A pagar, vencido" }, { "pagar", true, "A pagar, a vencer" }, { "aberto", true, L"Diferença em aberto" },
        { "recebido", true, "Recebido" }, { "pago", true, "Pago" } };
}

DataSet FramePosicaoPessoa::Buscar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>& ordem)
{
    m_lblResumo->SetLabelText(wxEmptyString); // se falhar, nao fica o de antes
    const Periodo periodo = LerPeriodo();
    const std::vector<DataSet::Coluna> colunas = Colunas();
    wxString filtro, campos, somas, ordenar;
    for (const wxString& palavra : wxStringTokenize(SemAcentos(texto))) {
        const wxString procurada = " LIKE " + Database()->Escapar("%" + EscaparLike(palavra) + "%") + " ESCAPE '!'";
        filtro += (filtro.empty() ? " WHERE (" : " AND (") + Database()->SqlSemAcentos("r.nome") + procurada + " OR " + Database()->SqlSemAcentos("r.id") +
            procurada + ")";
    }
    for (size_t i = 0; i < colunas.size(); i++) {
        campos += (i ? ", r." : "r.") + colunas[i].nome;
        if (i > 1) {
            somas += (i > 2 ? ", " : "") + ("ROUND(COALESCE(SUM(r." + colunas[i].nome + "), 0), 2)");
        }
    }
    for (const OrdemCampo& campo : ordem) {
        for (const DataSet::Coluna& coluna : colunas) {
            if (coluna.nome == campo.coluna) {
                ordenar += (coluna.numerica ? "r." + coluna.nome : Database()->SqlSemAcentos("r." + coluna.nome)) + (campo.decrescente ? " DESC, " : ", ");
            }
        }
    }
    const wxString posicao = " FROM (" + consulta.SqlDaPosicao(m_choEmpresa->Empresa(), periodo.de, periodo.ate,
        static_cast<ClassConsultaFinanceira::Mostrar>(m_choMostrar->GetSelection())) + ") r" + filtro;
    const std::vector<wxString> total = Database()->Execute("SELECT " + somas + posicao).linhas.at(0);
    DataSet dados = Database()->Execute("SELECT " + campos + posicao + " ORDER BY " + ordenar + Database()->SqlSemAcentos("r.nome") + ", r.id" +
        wxString::Format(" LIMIT %d OFFSET %d", quantidade, pular));
    for (auto& linha : dados.linhas) {
        for (size_t i = 2; i < linha.size(); i++) {
            linha[i] = FormatarNumero(linha[i], 2);
        }
    }
    const auto soma = [&](size_t i) {
        Decimal valor;
        Decimal::Ler(total[i], valor);
        return valor;
    };
    const auto dinheiro = [](const Decimal& valor) { return FormatarNumero(valor.Texto(2), 2); };
    m_lblResumo->SetLabelText(wxString::Format(L"A receber: %s, com %s vencidos     A pagar: %s, com %s vencidos     Recebido: %s     Pago: %s",
        dinheiro(soma(0) + soma(1)), dinheiro(soma(0)), dinheiro(soma(2) + soma(3)), dinheiro(soma(2)), dinheiro(soma(5)), dinheiro(soma(6))));
    return dados;
}

wxString FramePosicaoPessoa::ProcurarExcluido(const wxString& texto)
{
    return m_choMostrar->GetSelection() == 2 ? L"Nenhuma pessoa encontrada." :
        L"Nenhuma pessoa encontrada. Para procurar também nas outras, mude Mostrar, em cima da tabela.";
}

void FramePosicaoPessoa::Escolher(void)
{
    const int linha = LinhaAtual();
    if (linha < 0) {
        return;
    }
    try {
        const Periodo periodo = LerPeriodo();
        const wxString pessoa = Celula(linha, "id");
        FrameLancamentos(this, Database(), L"Posição de " + Celula(linha, "nome"),
            consulta.SqlDaPessoa(pessoa, m_choEmpresa->Empresa(), periodo.de, periodo.ate)).ShowModalTodos();
        Atualizar(); // um deles pode ter mudado
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}
