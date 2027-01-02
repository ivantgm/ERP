#include "FramePesquisaEntregaPendente.h"
#include "ClassParcelas.h"
#include "ClassRecebimentoPedido.h"
#include "ClassUsuario.h"
#include "FrameCadastroPedidoCompra.h"
#include "LookupChoice.h"
#include "Util.h"
#include "Vigencia.h"
#include <wx/datetime.h>
#include <wx/tokenzr.h>
#include <algorithm>

using Pendente = ClassRecebimentoPedido::Pendente;

FramePesquisaEntregaPendente::FramePesquisaEntregaPendente(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FramePesquisa(parent, "produto", database)
{
    SetTitle("Entregas pendentes");
    Tabela()->SetNomeArquivo("Entregas pendentes");
    SetRotuloEscolher("A&brir pedido");
    AdicionarFiltro(new wxStaticText(this, wxID_ANY, "Mostrar:"));
    m_choMostrar = new wxChoice(this, wxID_ANY);
    m_choMostrar->Append("Todas");
    m_choMostrar->Append(L"Só as atrasadas");
    m_choMostrar->SetSelection(0);
    AdicionarFiltro(m_choMostrar);
    m_choFornecedor = new LookupChoice(this, database, "fornecedor", "Todos os fornecedores", [this] { Repetir(); });
    AdicionarFiltro(m_choFornecedor);
    m_choProduto = new LookupChoice(this, database, "produto", "Todos os produtos", [this] { Repetir(); });
    AdicionarFiltro(m_choProduto);
    AdicionarFiltro(new wxStaticText(this, wxID_ANY, "Entrega"));
    AdicionarPeriodo();
    m_choMostrar->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { Repetir(); });
    SetSize(FromDIP(wxSize(1200, 560)));
    CentreOnParent();
}

std::vector<DataSet::Coluna> FramePesquisaEntregaPendente::Colunas(void) const
{
    return { { "id", true, "Pedido" }, { "posicao", true, "Item" }, { "entrega", false, "Entrega" }, { "atraso", true, "Dias de atraso" }, { "fornecedor", false, "Fornecedor" },
        { "sku", false, "SKU" }, { "descricao", false, "Produto" }, { "falta", true, "Falta" }, { "em_entrada", true, "Em entrada" }, { "un", false, "UN" }, { "empresa", false, "Empresa" } };
}

bool FramePesquisaEntregaPendente::TemRegistros(void)
{
    if (Database()->Execute("SELECT 1 FROM pedido_compra WHERE u_delete IS NULL AND situacao IN ('E', 'P') LIMIT 1").linhas.empty()) {
        throw ERPException(L"Nenhum pedido de compra espera entrega. Só entram aqui os enviados e os recebidos em parte.");
    }
    return true;
}

wxString FramePesquisaEntregaPendente::ProcurarExcluido(const wxString& texto)
{
    return L"Nenhuma entrega encontrada. Para procurar também nas outras, mude os filtros em cima da tabela.";
}

static wxString Dia(const wxString& iso)
{
    return iso.empty() ? wxString() : DataNaTela(ClassRecebimentoPedido::Json(iso.utf8_string()));
}

static int Atraso(const Pendente& pendente)
{
    return pendente.Atrasada() ? ClassParcelas::DiasEntre(pendente.data, wxDateTime::Today().FormatISODate()) : 0;
}

// Menor que zero se "uma" vem antes, na ordem crescente.
static int Comparar(const Pendente& uma, const Pendente& outra, const wxString& coluna)
{
    const auto texto = [](const wxString& um, const wxString& outro) { return SemAcentos(um).Lower().Cmp(SemAcentos(outro).Lower()); };
    const auto numero = [](const Decimal& um, const Decimal& outro) { return (um - outro).Sinal(); };
    const auto inteiro = [&](const wxString& um, const wxString& outro) {
        Decimal a, b;
        Decimal::Ler(um, a);
        Decimal::Ler(outro, b);
        return numero(a, b);
    };
    return coluna == "id" ? inteiro(uma.item.pedido, outra.item.pedido) : coluna == "posicao" ? inteiro(uma.item.posicao, outra.item.posicao) :
        coluna == "entrega" ? (uma.data.empty() != outra.data.empty() ? (uma.data.empty() ? 1 : -1) : uma.data.Cmp(outra.data)) : // a sem data fica por ultimo
        coluna == "atraso" ? Atraso(uma) - Atraso(outra) : coluna == "fornecedor" ? texto(uma.fornecedor, outra.fornecedor) : coluna == "sku" ? texto(uma.sku, outra.sku) :
        coluna == "descricao" ? texto(uma.item.descricao, outra.item.descricao) : coluna == "falta" ? numero(uma.falta, outra.falta) :
        coluna == "em_entrada" ? numero(uma.em_entrada, outra.em_entrada) : coluna == "un" ? texto(uma.item.unidade, outra.item.unidade) : texto(uma.empresa, outra.empresa);
}

// As entregas programadas ficam juntas em uma coluna so: le todas as que faltam, e filtra e ordena aqui.
DataSet FramePesquisaEntregaPendente::Buscar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>& ordem)
{
    const Periodo periodo = LerPeriodo();
    const bool so_atrasadas = m_choMostrar->GetSelection() == 1;
    const wxArrayString palavras = wxStringTokenize(SemAcentos(texto).Lower());
    std::vector<std::pair<Pendente, std::vector<wxString>>> achadas; // com a linha da tabela
    for (const Pendente& pendente : ClassRecebimentoPedido(*Database()).Pendentes(m_choFornecedor->Chave(), m_choProduto->Chave())) {
        if ((so_atrasadas && !pendente.Atrasada()) || (!periodo.de.empty() && pendente.data < periodo.de) ||
                (!periodo.ate.empty() && (pendente.data.empty() || pendente.data > periodo.ate))) {
            continue;
        }
        const int atraso = Atraso(pendente);
        const std::vector<wxString> linha = { pendente.item.pedido, pendente.item.posicao, Dia(pendente.data), atraso > 0 ? wxString::Format("%d", atraso) : wxString(), pendente.fornecedor,
            pendente.sku, pendente.item.descricao, ClassRecebimentoPedido::Mostrar(pendente.falta), pendente.em_entrada.Sinal() > 0 ? ClassRecebimentoPedido::Mostrar(pendente.em_entrada) : wxString(),
            pendente.item.unidade, pendente.empresa };
        if (std::all_of(palavras.begin(), palavras.end(), [&](const wxString& palavra) {
                return std::any_of(linha.begin(), linha.end(), [&](const wxString& celula) { return SemAcentos(celula).Lower().Contains(palavra); }); })) {
            achadas.push_back({ pendente, linha });
        }
    }
    std::stable_sort(achadas.begin(), achadas.end(), [&](const auto& uma, const auto& outra) {
        for (const OrdemCampo& campo : ordem.empty() ? std::vector<OrdemCampo>{ { "entrega", false } } : ordem) {
            const int compara = Comparar(uma.first, outra.first, campo.coluna);
            if (compara != 0) {
                return campo.decrescente ? compara > 0 : compara < 0;
            }
        }
        return false;
    });
    DataSet dados;
    dados.colunas = Colunas();
    atrasadas.clear();
    for (size_t i = pular; i < achadas.size() && i < static_cast<size_t>(pular) + quantidade; i++) {
        dados.linhas.push_back(achadas[i].second);
        atrasadas.push_back(achadas[i].first.Atrasada());
    }
    return dados;
}

void FramePesquisaEntregaPendente::AoMostrar(void)
{
    for (int linha = 0; linha < Tabela()->GetNumberRows() && linha < static_cast<int>(atrasadas.size()); linha++) {
        for (int coluna = 0; coluna < Tabela()->GetNumberCols(); coluna++) {
            Tabela()->SetCellTextColour(linha, coluna, atrasadas[linha] ? wxColour(192, 0, 0) : Tabela()->GetDefaultCellTextColour());
        }
    }
}

void FramePesquisaEntregaPendente::Escolher(void)
{
    const int linha = LinhaAtual();
    if (linha < 0) {
        return;
    }
    try {
        if (!ClassUsuario(*Database()).Pode("pedido_compra")) {
            throw ERPException(L"Seu usuário não tem acesso aos pedidos de compra.");
        }
        (new FrameCadastroPedidoCompra(this, Database()))->ShowModal(Celula(linha, "id"));
        Atualizar();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}
