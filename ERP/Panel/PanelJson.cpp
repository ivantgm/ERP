#include "PanelJson.h"
#include "BalaoAjuda.h"
#include "ChoiceCtrl.h"
#include "ClassEstrutura.h"
#include "ArquivoBanco.h"
#include "ClassImagem.h"
#include "FileCtrl.h"
#include "FrameJson.h"
#include "Grid.h"
#include "JSONCtrlFactory.h"
#include "Lookup.h"
#include "Miniatura.h"
#include "Util.h"
#include <wx/display.h>
#include <wx/filedlg.h>
#include <wx/notebook.h>
#include <wx/wupdlock.h>
#include <wx/scrolwin.h>
#include <algorithm>
#include <numeric>

using Json = PanelJson::Json;

// Tamanhos em caracteres. Quando a soma dos campos passa do maximo, comeca outra linha.
static const int TAMANHO_MAXIMO_LINHA = 96;
static const int TAMANHO_MINIMO_CAMPO = 8;

// Altura minima de uma tabela. Nas abas ela e baixa, para o formulario caber na janela sem a barra
// de rolagem; o espaco que sobrar na janela continua sendo dela.
static const int ALTURA_TABELA = 160;
static const int ALTURA_TABELA_NA_ABA = 90;
static const size_t BOTAO_EDITAR = 1; // a posicao dele em Tabela::botoes

PanelJson::PanelJson(wxWindow* parent, const wxString& titulo, const Json& dados, const Json& estrutura,
    FuncoesLookup lookups)
    : wxPanel(parent), estrutura(estrutura), dados(dados), lookups(std::move(lookups))
{
    if (!dados.is_structured()) {
        throw ERPException(L"O JSON precisa ser um objeto ou uma lista para virar formulário.");
    }

    m_rolagem = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
        wxVSCROLL | wxHSCROLL | wxTAB_TRAVERSAL);
    m_rolagem->SetScrollRate(10, 10);
    wxBoxSizer* conteudo = new wxBoxSizer(wxVERTICAL);
    if (this->dados.is_object()) {
        CriarFormulario(m_rolagem, conteudo, this->dados, this->estrutura, wxEmptyString);
    }
    else {
        CriarTabela(m_rolagem, conteudo, this->dados, this->estrutura, titulo, Json::json_pointer());
    }
    m_rolagem->SetSizer(conteudo);

    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(m_rolagem, 1, wxEXPAND);
    SetSizer(principal);
    caminho_base = TextoDoAtributo(Atributo(this->estrutura, "banco"), "tabela");
    Bind(wxEVT_CHAR_HOOK, &PanelJson::OnTecla, this);
    PermitirEdicao(true); // bloqueia os campos que a estrutura diz que nao sao editaveis
}

// Abre as abas em que o controle esta.
static void AbrirAbas(wxWindow* controle)
{
    for (wxWindow* janela = controle; !janela->IsTopLevel(); janela = janela->GetParent()) {
        if (wxNotebook* abas = wxDynamicCast(janela->GetParent(), wxNotebook)) {
            abas->SetSelection(abas->FindPage(janela));
        }
    }
}

int PanelJson::Aba(void) const
{
    return m_abas ? m_abas->GetSelection() : -1;
}

void PanelJson::SetAba(int aba)
{
    if (m_abas && aba >= 0 && aba < static_cast<int>(m_abas->GetPageCount())) {
        m_abas->ChangeSelection(aba);
    }
}

PanelJson::~PanelJson(void)
{
    // Se a janela toda esta fechando, o wxWidgets fecha os itens junto com ela. No Linux, ela ja nem existe aqui.
    const wxWindow* janela = wxGetTopLevelParent(this);
    if (janela && !janela->IsBeingDeleted()) {
        for (FrameJson* frame : ItensAbertos()) {
            frame->Destroy();
        }
    }
}

bool PanelJson::MostrarAjuda(wxWindow* janela, const std::vector<const Json*>& nos)
{
    wxString titulo, hint, secao;
    for (const Json* no : nos) {
        if (hint.empty()) {
            hint = TextoDoAtributo(*no, "hint");
            titulo = TextoDoAtributo(*no, "caption");
        }
        if (secao.empty()) {
            secao = TextoDoAtributo(*no, "ajuda");
        }
    }
    wxWindow* tela = wxGetTopLevelParent(janela);
    const TelaComAjuda* com_ajuda = dynamic_cast<const TelaComAjuda*>(tela);
    if (secao.empty() && com_ajuda) {
        secao = com_ajuda->SecaoAjuda();
    }
    if (!hint.empty()) {
        BalaoAjuda::Mostrar(janela, titulo.empty() ? wxString("Ajuda") : titulo, hint, secao);
    }
    else if (!secao.empty()) {
        BalaoAjuda::MostrarDaTela(tela, secao);
    }
    return !hint.empty() || !secao.empty();
}

void PanelJson::OnTecla(wxKeyEvent& event)
{
    wxWindow* foco = FindFocus();
    if (foco && event.GetKeyCode() == WXK_F1 && event.GetModifiers() == wxMOD_NONE) {
        std::vector<const Json*> nos;
        for (const wxWindow* janela = foco; janela && janela != this; janela = janela->GetParent()) {
            const auto ajuda = ajudas.find(janela);
            if (ajuda != ajudas.end()) {
                nos.push_back(ajuda->second.no);
            }
        }
        nos.push_back(&estrutura);
        if (MostrarAjuda(foco, nos)) {
            return;
        }
    }
    if ((event.GetKeyCode() == WXK_RETURN || event.GetKeyCode() == WXK_NUMPAD_ENTER) && event.GetModifiers() == wxMOD_NONE) {
        const auto campo = ajudas.find(foco);
        if (edicao && campo != ajudas.end() && campo->second.no->contains("busca")) {
            foco->Navigate(); // sair do campo faz a busca
            return;
        }
    }
    if (event.GetKeyCode() == WXK_F1 && event.GetModifiers() == (wxMOD_CONTROL | wxMOD_SHIFT)) {
        const wxString caminho = CaminhoDoFoco();
        if (!caminho.empty()) {
            try {
                CopiarTexto(caminho);
            }
            catch (const ERPException& e) {
                wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
            }
            return;
        }
    }
    event.Skip();
}

wxString PanelJson::ComBase(const wxString& caminho) const
{
    // Em um cadastro que herda de outro, o campo proprio e da tabela dele.
    const wxString primeiro = caminho.BeforeFirst('.').BeforeFirst('[');
    const wxString origem = TextoDoAtributo(NoDoCampo(estrutura, primeiro.utf8_string()), "origem");
    const wxString& base = origem.empty() ? caminho_base : origem;
    return base + (base.empty() || caminho.StartsWith("[") ? "" : ".") + caminho;
}

wxString PanelJson::CaminhoDoFoco(void) const
{
    wxString caminho;
    for (const wxWindow* janela = FindFocus(); janela && janela != this; janela = janela->GetParent()) {
        for (const Tabela& tabela : tabelas) {
            if (tabela.grid == janela) {
                const int coluna = tabela.grid->GetGridCursorCol() - (tabela.coluna_item ? 1 : 0);
                caminho = "[]";
                if (coluna >= 0 && coluna < static_cast<int>(tabela.chaves.size())) {
                    caminho += "." + wxString::FromUTF8(tabela.chaves[coluna]);
                }
            }
        }
        const auto ajuda = ajudas.find(janela);
        if (ajuda != ajudas.end()) {
            caminho = ajuda->second.caminho + caminho;
            break;
        }
    }
    return caminho.empty() ? caminho : ComBase(caminho);
}

const Json& PanelJson::LerDados(void)
{
    for (FrameJson* frame : ItensAbertos()) {
        if (frame->Alterado()) {
            frame->TrazerParaFrente();
            throw ERPException(wxString::Format(
                L"A janela \"%s\" tem alterações. Salve ou cancele essa janela antes.", frame->GetTitle()));
        }
    }

    // Confere todos antes de mudar algum.
    std::vector<Json> novos;
    for (const Campo& campo : campos) {
        try {
            if (campo.visivel) {
                campo.controle->Resolver();
            }
            novos.push_back(ValorDaTela(campo));
        }
        catch (const ERPException&) {
            AbrirAbas(campo.controle->Janela());
            campo.controle->Focar();
            throw;
        }
    }
    for (size_t i = 0; i < campos.size(); i++) {
        *campos[i].valor = std::move(novos[i]);
        if (campos[i].visivel) {
            campos[i].controle->Confirmar(*campos[i].valor);
        }
    }
    return dados;
}

bool PanelJson::Alterado(void) const
{
    const std::vector<FrameJson*> itens = ItensAbertos();
    return alterado || std::any_of(itens.begin(), itens.end(), [](const FrameJson* frame) { return frame->Alterado(); });
}

void PanelJson::MarcarAlterado(void)
{
    alterado = true;
    if (ao_alterar) {
        ao_alterar();
    }
}

void PanelJson::MudouLista(size_t indice)
{
    MarcarAlterado();
    if (ao_mudar) {
        ao_mudar(tabelas[indice].caminho);
    }
}

void PanelJson::SetLerArquivo(JSONCtrl::FuncaoLerArquivo funcao)
{
    ler_arquivo = std::move(funcao);
    for (const Campo& campo : campos) {
        campo.controle->SetLerArquivo(ler_arquivo);
    }
    for (const Tabela& tabela : tabelas) {
        if (tabela.miniatura) {
            tabela.miniatura->SetLerArquivo(ler_arquivo);
        }
    }
}

void PanelJson::PermitirEdicao(bool permitir)
{
    const wxWindowUpdateLocker bloqueio(this);
    edicao = permitir;
    for (const Campo& campo : campos) {
        campo.controle->PermitirEdicao(permitir && campo.controle->Editavel());
    }
    for (const Tabela& tabela : tabelas) {
        for (wxButton* botao : tabela.botoes) { // sem nenhum, o painel deles some
            tabela.grid->MostrarBotao(botao, permitir);
        }
    }
    for (FrameJson* frame : ItensAbertos()) {
        frame->PermitirEdicao(permitir);
    }
}

void PanelJson::Limpar(void)
{
    for (FrameJson* frame : ItensAbertos()) {
        frame->Destroy();
    }
    for (const Campo& campo : campos) {
        campo.controle->Limpar();
    }
    for (Tabela& tabela : tabelas) {
        *tabela.lista = Json::array();
        tabela.ids.clear();
        MostrarTabela(&tabela - tabelas.data(), -1);
    }
    AtualizarVisiveis();
}

bool PanelJson::FocarPrimeiroCampo(void)
{
    const auto campo = std::find_if(campos.begin(), campos.end(), [](const Campo& item) { return item.visivel && item.controle->Editavel(); });
    if (campo != campos.end()) {
        AbrirAbas(campo->controle->Janela());
        campo->controle->Focar();
    }
    return campo != campos.end();
}

PanelJson::Campo* PanelJson::Procurar(const Json::json_pointer& caminho)
{
    const Json* valor = dados.contains(caminho) ? &dados.at(caminho) : nullptr;
    const auto campo = std::find_if(campos.begin(), campos.end(), [&](const Campo& item) { return item.valor == valor; });
    return campo != campos.end() ? &*campo : nullptr;
}

void PanelJson::FocarCampo(const Json::json_pointer& caminho)
{
    if (const Campo* campo = Procurar(caminho)) {
        AbrirAbas(campo->controle->Janela());
        campo->controle->Focar();
        return;
    }
    for (const Tabela& tabela : tabelas) {
        if (dados.contains(caminho) && tabela.lista == &dados.at(caminho)) {
            AbrirAbas(tabela.grid);
            tabela.grid->SetFocus();
        }
    }
}

Json PanelJson::ValorDaTela(const Campo& campo)
{
    return campo.visivel ? campo.controle->LerValor() : JSONCtrlFactory::ValorVazio(campo.controle->No(), *campo.valor);
}

Json PanelJson::LerCampo(const Json::json_pointer& caminho)
{
    if (const Campo* campo = Procurar(caminho)) {
        return ValorDaTela(*campo);
    }
    for (const Tabela& tabela : tabelas) {
        if (dados.contains(caminho) && tabela.lista == &dados.at(caminho)) {
            return *tabela.lista;
        }
    }
    return Json();
}

void PanelJson::Preencher(const Json::json_pointer& caminho, const Json& valor)
{
    if (const Campo* campo = Procurar(caminho)) {
        campo->controle->Preencher(valor);
        alterado = true;
        AtualizarVisiveis();
    }
}

Json PanelJson::LerTela(void) const
{
    Json tela = dados;
    for (const Campo& campo : campos) {
        Json& valor = tela[Json::json_pointer(campo.pasta + campo.chave)];
        try {
            valor = ValorDaTela(campo);
        }
        catch (const ERPException&) {
            valor = JSONCtrlFactory::ValorVazio(campo.controle->No(), *campo.valor);
        }
    }
    return tela;
}

// Os que nao tem controle, dentro dos objetos.
static void CopiarOcultos(Json& dados, const Json& novos, const Json& estrutura)
{
    for (auto& campo : dados.items()) {
        const Json& no = NoDoCampo(estrutura, campo.key());
        const auto novo = novos.find(campo.key());
        if (novo == novos.end()) {
            continue;
        }
        if (Marcado(no, "oculto")) {
            campo.value() = *novo;
        }
        else if (campo.value().is_object() && TextoDoAtributo(Atributo(no, "banco"), "gravar") != "lookup") {
            CopiarOcultos(campo.value(), *novo, no);
        }
    }
}

void PanelJson::PreencherTela(const Json& novos)
{
    const wxWindowUpdateLocker bloqueio(this);
    const Json tela = LerTela();
    CopiarOcultos(dados, novos, estrutura);
    for (const Campo& campo : campos) {
        const Json::json_pointer caminho(campo.pasta + campo.chave);
        if (novos.at(caminho) != tela.at(caminho)) {
            campo.controle->Preencher(novos.at(caminho));
            alterado = true;
        }
    }
    AtualizarVisiveis();
}

void PanelJson::AtualizarItens(const Json::json_pointer& caminho, const Json& itens)
{
    for (size_t i = 0; i < tabelas.size(); i++) {
        Tabela& tabela = tabelas[i];
        if (tabela.caminho == caminho && tabela.lista->size() == itens.size() && *tabela.lista != itens) {
            const int item = ItemDaLinha(tabela, tabela.grid->GetGridCursorRow());
            *tabela.lista = itens;
            alterado = true;
            MostrarTabela(i, item);
        }
    }
}

void PanelJson::TrocarItens(const Json::json_pointer& caminho, const Json& itens)
{
    for (size_t i = 0; i < tabelas.size(); i++) {
        Tabela& tabela = tabelas[i];
        if (tabela.caminho != caminho) {
            continue;
        }
        for (const int id : tabela.ids) {
            const auto aberto = itens_abertos.find(id);
            if (aberto != itens_abertos.end() && aberto->second) {
                aberto->second->Destroy();
            }
        }
        *tabela.lista = itens;
        tabela.ids.clear();
        for (size_t j = 0; j < itens.size(); j++) {
            tabela.ids.push_back(proximo_id++);
        }
        AcertarPosicoes(tabela);
        MostrarTabela(i, -1);
        MudouLista(i);
    }
}

void PanelJson::AdicionarBotao(const Json::json_pointer& caminho, const wxString& rotulo, const wxArtID& icone, std::function<void(void)> funcao)
{
    for (Tabela& tabela : tabelas) {
        if (tabela.caminho != caminho) {
            continue;
        }
        wxButton* botao = tabela.grid->AdicionarBotao(rotulo, icone, [this, funcao] {
            CallAfter([this, funcao] { // depois que o botao devolver o foco para a tabela
                try {
                    funcao();
                }
                catch (const ERPException& e) {
                    wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
                }
            });
        }, Grid::Painel::EmCima);
        tabela.botoes.push_back(botao);
        tabela.grid->MostrarBotao(botao, edicao);
    }
}

void PanelJson::EscolherOpcao(const Json::json_pointer& caminho, const Json& valor)
{
    const Campo* campo = Procurar(caminho);
    if (ChoiceCtrl* lista = campo ? dynamic_cast<ChoiceCtrl*>(campo->controle) : nullptr) {
        lista->Escolher(valor);
        AtualizarVisiveis();
    }
}

void PanelJson::SetTextoVazio(const Json::json_pointer& caminho, const wxString& texto)
{
    const Campo* campo = Procurar(caminho);
    if (campo) {
        campo->controle->SetTextoVazio(texto);
    }
}

void PanelJson::BloquearLista(const Json::json_pointer& caminho)
{
    for (Tabela& tabela : tabelas) {
        for (size_t i = tabela.botoes.size(); tabela.caminho == caminho && i-- > 0;) {
            if (i != BOTAO_EDITAR) {
                tabela.grid->MostrarBotao(tabela.botoes[i], false);
                tabela.botoes.erase(tabela.botoes.begin() + i);
            }
        }
    }
}

int PanelJson::ItemAtual(const Json::json_pointer& caminho) const
{
    const auto tabela = std::find_if(tabelas.begin(), tabelas.end(), [&](const Tabela& uma) { return uma.caminho == caminho; });
    return tabela == tabelas.end() ? -1 : ItemDaLinha(*tabela, tabela->grid->GetGridCursorRow());
}

void PanelJson::Bloquear(const Json::json_pointer& caminho)
{
    if (Campo* campo = Procurar(caminho)) {
        campo->controle->Bloquear();
        campo->controle->PermitirEdicao(false);
    }
}

void PanelJson::Destacar(const std::function<bool(const Json::json_pointer&)>& destacado)
{
    static const wxColour LARANJA(208, 96, 0); // se le no fundo claro e no escuro
    for (const Campo& campo : campos) {
        const bool destacar = destacado(Json::json_pointer(campo.pasta + campo.chave));
        if (destacar != (campo.rotulo->GetForegroundColour() == LARANJA)) {
            campo.rotulo->SetForegroundColour(destacar ? LARANJA : wxNullColour);
            campo.rotulo->Refresh();
        }
    }
}

wxSize PanelJson::TamanhoFormulario(void) const
{
    return m_rolagem->GetSizer()->GetMinSize();
}

wxSize PanelJson::TamanhoDaJanela(const wxTopLevelWindow* janela) const
{
    const wxWindow* pai = janela->GetParent();
    const wxSize tela = wxDisplay(pai ? pai : janela).GetClientArea().GetSize();
    wxSize tamanho = FromDIP(wxSize(760, 420));
    const bool tem_tabela = m_abas && !tabelas.empty();
    tamanho.IncTo(TamanhoFormulario() + extra_da_janela + FromDIP(wxSize(0, tem_tabela ? ALTURA_TABELA - ALTURA_TABELA_NA_ABA : 0)));
    tamanho.DecTo(wxSize(tela.x * 9 / 10, tela.y * 9 / 10));
    return tamanho;
}

void PanelJson::AjustarJanela(wxTopLevelWindow* janela, const wxSize& extra)
{
    ajustada = janela;
    extra_da_janela = extra;
    janela->SetSize(TamanhoDaJanela(janela));
    janela->CentreOnParent();
}

// "endereco.", de um prefixo, vira "/endereco/".
static std::string CaminhoJson(const wxString& prefixo)
{
    std::string caminho = "/" + prefixo.utf8_string();
    std::replace(caminho.begin(), caminho.end(), '.', '/');
    return caminho;
}

void PanelJson::CriarFormulario(wxWindow* painel, wxSizer* sizer, Json& objeto, const Json& no, const wxString& prefixo)
{
    CriarCampos(painel, sizer, objeto, no, prefixo);
    CriarAbas(painel, sizer, objeto, no, prefixo);
}

void PanelJson::CriarCampos(wxWindow* painel, wxSizer* sizer, Json& objeto, const Json& no, const wxString& prefixo)
{
    Linhas area;
    const std::string pasta = CaminhoJson(prefixo);
    for (auto& item : objeto.items()) {
        Json& valor = item.value();
        const Json& no_campo = NoDoCampo(no, item.key());
        const wxString tipo = TextoDoAtributo(no_campo, "tipo");
        const bool mostrar_nulo = !tipo.empty() && tipo != "objeto" && tipo != "lista";
        const bool lookup = valor.is_object() && EhLookup(no_campo);
        if ((valor.is_structured() && !lookup) || (valor.is_null() && !mostrar_nulo) || Marcado(no_campo, "oculto")) {
            continue;
        }

        // O rotulo vem antes do campo, para a ordem do Tab e das teclas de atalho.
        const wxString nome = NomeDoCampo(no_campo, item.key(), prefixo);
        const wxString texto_rotulo = Atributo(no_campo, "rotulo").is_string() ? TextoDoAtributo(no_campo, "rotulo") : nome;
        wxStaticText* rotulo = new wxStaticText(painel, wxID_ANY, wxControl::EscapeMnemonics(texto_rotulo));
        JSONCtrl* campo = valor.is_object() ? CriarLookup(painel, { &no_campo, nome }, valor) :
            JSONCtrlFactory::Criar(painel, { &no_campo, nome }, valor);
        wxWindow* controle = campo->Janela();
        campo->Confirmar(valor);
        const Json::json_pointer caminho(pasta + item.key());
        campo->ao_alterar = [this, caminho] {
            AtualizarVisiveis();
            MarcarAlterado();
            if (ao_mudar) {
                ao_mudar(caminho);
            }
        };
        const int largura = TamanhoDoAtributo(no_campo, "largura");
        const int tamanho = std::clamp(largura > 0 ? largura : std::max(campo->Largura(), static_cast<int>(texto_rotulo.length())),
            TAMANHO_MINIMO_CAMPO, TAMANHO_MAXIMO_LINHA);

        wxBoxSizer* coluna = nullptr;
        if (!campo->ComRotulo()) {
            rotulo->Destroy(); // o controle ja tem o texto
        }
        else {
            coluna = new wxBoxSizer(wxVERTICAL);
            coluna->Add(rotulo, 0, wxBOTTOM, 2);
            coluna->Add(controle, 0, campo->Estica() ? wxEXPAND : 0);
        }
        area.celulas.push_back({ campos.size(), coluna, tamanho });
        campos.push_back({ &valor, campo, campo->Texto(), pasta, item.key(), coluna ? static_cast<wxWindow*>(rotulo) : controle });
        campos.back().visivel = AtenderCondicao(campos.back());
        ajudas[controle] = { &no_campo, prefixo + wxString::FromUTF8(item.key()) };
        if (const Lookup* do_campo = dynamic_cast<const Lookup*>(campo)) {
            for (const Lookup::Edit& edit : do_campo->Edits()) {
                ajudas[edit.controle] = { &NoDoCampo(no_campo, edit.campo),
                    prefixo + wxString::FromUTF8(item.key() + "." + edit.campo) };
            }
        }
        const Json* objeto_no = &no;
        controle->Bind(wxEVT_KILL_FOCUS, [this, caminho, objeto_no](wxFocusEvent& event) {
            event.Skip();
            Buscar(*objeto_no, caminho);
            CallAfter([this, caminho] { ConferirAoSair(caminho); }); // o foco ainda esta mudando
            if (ao_sair) {
                ao_sair(caminho);
            }
        });
    }
    if (!area.celulas.empty()) {
        area.sizer = new wxBoxSizer(wxVERTICAL);
        sizer->Add(area.sizer, 0, wxEXPAND);
        Distribuir(area);
        areas.push_back(area);
    }
}

void PanelJson::Distribuir(const Linhas& area)
{
    for (const wxSizerItem* item : area.sizer->GetChildren()) {
        while (!item->GetSizer()->IsEmpty()) {
            item->GetSizer()->Detach(0);
        }
    }
    area.sizer->Clear();

    wxBoxSizer* linha = nullptr;
    int tamanho_linha = 0;
    bool nova_linha = false;
    for (const Linhas::Celula& celula : area.celulas) {
        const Campo& campo = campos[celula.campo];
        nova_linha = nova_linha || Marcado(campo.controle->No(), "nova_linha"); // tambem de um que nao aparece
        if (celula.coluna) {
            celula.coluna->ShowItems(campo.visivel);
        }
        else {
            campo.controle->Janela()->Show(campo.visivel);
        }
        if (!campo.visivel) {
            continue;
        }
        if (!linha || tamanho_linha + celula.tamanho > TAMANHO_MAXIMO_LINHA || nova_linha) {
            linha = new wxBoxSizer(wxHORIZONTAL);
            area.sizer->Add(linha, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 6);
            tamanho_linha = 0;
            nova_linha = false;
        }
        tamanho_linha += celula.tamanho;
        // Cada campo ocupa a linha em proporcao ao seu tamanho; a caixa de marcar e os numeros nao esticam.
        if (celula.coluna) {
            linha->Add(celula.coluna, campo.controle->Estica() ? celula.tamanho : 0, wxRIGHT, 6);
        }
        else {
            linha->Add(campo.controle->Janela(), 0, wxALIGN_BOTTOM | wxRIGHT | wxBOTTOM, 4);
        }
    }
}

// Procura so nos campos ja criados: o que decide vem antes no layout, e por isso nao ha voltas.
wxString PanelJson::ValorParaCondicao(const std::string& pasta, const std::string& nome) const
{
    std::string caminho = nome[0] == '/' ? nome : pasta + nome;
    std::replace(caminho.begin(), caminho.end(), '.', '/');
    const Json::json_pointer completo(caminho);
    for (const Campo& campo : campos) {
        const Json::json_pointer do_campo(campo.pasta + campo.chave);
        const bool dentro = completo != do_campo && !completo.empty() && completo.parent_pointer() == do_campo; // de um lookup
        if (completo != do_campo && !dentro) {
            continue;
        }
        if (!campo.visivel) {
            return wxString();
        }
        try {
            const Json valor = campo.controle->LerValor();
            return TextoDoJson(dentro ? Atributo(valor, completo.back().c_str()) : valor);
        }
        catch (const ERPException&) {
            return wxString(); // ainda vazio ou incompleto
        }
    }
    if (!dados.contains(completo) || dados.at(completo).is_structured()) {
        throw ERPException(wxString::Format(L"O campo \"%s\", usado em \"visivel_se\", não existe ou não vem antes do que depende dele.",
            wxString::FromUTF8(nome)));
    }
    return TextoDoJson(dados.at(completo)); // um campo oculto
}

bool PanelJson::AtenderCondicao(const Campo& campo) const
{
    const Json& condicao = Atributo(campo.controle->No(), "visivel_se");
    if (condicao.is_null()) {
        return true;
    }
    const auto atende = [&](const Json& alternativa) {
        for (const auto& item : alternativa.items()) {
            const wxString atual = ValorParaCondicao(campo.pasta, item.key());
            if (std::none_of(item.value().begin(), item.value().end(), [&](const Json& valor) { return atual.Matches(TextoDoJson(valor)); })) {
                return false;
            }
        }
        return true;
    };
    return condicao.is_array() ? std::any_of(condicao.begin(), condicao.end(), atende) : atende(condicao);
}

void PanelJson::AtualizarVisiveis(void)
{
    std::vector<bool> mudou(campos.size(), false);
    for (size_t i = 0; i < campos.size(); i++) { // na ordem: um pode depender de outro que tambem some
        const bool visivel = AtenderCondicao(campos[i]);
        mudou[i] = visivel != campos[i].visivel;
        campos[i].visivel = visivel;
    }
    if (std::find(mudou.begin(), mudou.end(), true) == mudou.end()) {
        return;
    }
    const wxWindowUpdateLocker bloqueio(this);
    std::vector<wxWindow*> paineis;
    for (const Linhas& area : areas) {
        if (std::any_of(area.celulas.begin(), area.celulas.end(), [&](const Linhas::Celula& celula) { return mudou[celula.campo]; })) {
            Distribuir(area);
            paineis.push_back(campos[area.celulas[0].campo].controle->Janela()->GetParent());
            paineis.back()->InvalidateBestSize(); // as abas guardam o tamanho das paginas
        }
    }
    if (ajustada && !ajustada->IsMaximized()) {
        wxSize tamanho = ajustada->GetSize();
        tamanho.IncTo(TamanhoDaJanela(ajustada));
        if (tamanho != ajustada->GetSize()) {
            ajustada->SetSize(tamanho);
        }
    }
    m_rolagem->FitInside();
    m_rolagem->Layout();
    for (wxWindow* painel : paineis) { // por ultimo, ja com o tamanho novo
        painel->Layout();
    }
}

void PanelJson::ConferirAoSair(const Json::json_pointer& caminho)
{
    const Campo* campo = Procurar(caminho);
    if (!campo || !edicao || !campo->controle->Editavel() || !campo->controle->ConfereAoSair() ||
        !campo->controle->Mudou()) { // o que ja estava gravado, mesmo errado, nao prende a pessoa
        return;
    }
    // Nos botoes da tela, nao: o Cancelar vale com qualquer texto, e o Gravar ja confere.
    wxWindow* foco = FindFocus();
    if (!foco || foco == campo->controle->Janela() || !IsDescendant(foco)) {
        return;
    }
    try {
        campo->controle->Conferir();
    }
    catch (const ERPException& e) {
        AbrirAbas(campo->controle->Janela());
        campo->controle->Focar();
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}

bool PanelJson::EhLookup(const Json& no) const
{
    return lookups.pesquisar && TextoDoAtributo(Atributo(no, "banco"), "gravar") == "lookup";
}

void PanelJson::Buscar(const Json& no, const Json::json_pointer& caminho)
{
    Campo* origem = Procurar(caminho);
    if (!origem || !buscar || !edicao || !origem->controle->No().contains("busca") ||
        origem->controle->Texto() == origem->buscado) {
        return;
    }
    wxString valor;
    try {
        valor = TextoDoJson(origem->controle->LerValor());
    }
    catch (const ERPException&) {
        return; // incompleto: quem avisa e o Salvar
    }
    origem->buscado = origem->controle->Texto();
    if (valor.empty()) {
        return;
    }
    try {
        const Json achado = buscar(no, caminho.back(), valor);
        const wxWindowUpdateLocker bloqueio(this);
        for (const auto& item : achado.items()) {
            const Campo* destino = Procurar(caminho.parent_pointer() / item.key());
            if (destino && destino != origem) {
                destino->controle->Preencher(item.value());
            }
        }
        if (!achado.empty()) {
            MarcarAlterado();
        }
    }
    catch (const ERPException& e) {
        const wxString mensagem = e.Mensagem(); // o foco ainda esta mudando
        CallAfter([this, mensagem] { wxMessageBox(mensagem, "Erro", wxOK | wxICON_ERROR, this); });
    }
}

JSONCtrl* PanelJson::CriarLookup(wxWindow* painel, const JSONCtrl::Campo& campo, const Json& valor)
{
    const Json* no = campo.no;
    Lookup::Funcoes funcoes;
    funcoes.texto = [no](const std::string& nome, const Json& valor) {
        return JSONCtrlFactory::TextoDaCelula(Atributo(valor, nome.c_str()), NoDoCampo(*no, nome));
    };
    funcoes.ler = [this, no](const std::string& nome, const wxString& codigo) { return lookups.ler(*no, nome, codigo); };
    funcoes.pesquisar = [this, no](const wxString& texto, bool mostrar, Json& valor) {
        return lookups.pesquisar(wxGetTopLevelParent(this), *no, texto, mostrar, valor);
    };
    funcoes.cadastrar = [this, no](Json& valor) { return lookups.cadastrar(wxGetTopLevelParent(this), *no, valor); };
    return new Lookup(painel, this, campo, Lookup::EditsDaEstrutura(*no), valor, JSONCtrlFactory::ValorVazio(*no, valor), funcoes);
}

void PanelJson::CriarAbas(wxWindow* painel, wxSizer* sizer, Json& objeto, const Json& no, const wxString& prefixo)
{
    wxNotebook* abas = nullptr;
    for (auto& item : objeto.items()) {
        Json& valor = item.value();
        const Json& no_campo = NoDoCampo(no, item.key());
        const bool lista = valor.is_array() && (!valor.empty() || !Atributo(no_campo, "campos").empty());
        if (!(valor.is_object() && !EhLookup(no_campo)) && !lista || Marcado(no_campo, "oculto")) {
            continue;
        }
        if (!abas) {
            abas = new wxNotebook(painel, wxID_ANY);
        }
        const wxString nome = NomeDoCampo(no_campo, item.key(), prefixo);
        wxPanel* pagina = new wxPanel(abas);
        ajudas[pagina] = { &no_campo, prefixo + wxString::FromUTF8(item.key()) };
        wxBoxSizer* conteudo = new wxBoxSizer(wxVERTICAL);
        wxString titulo = nome;
        if (valor.is_object()) {
            CriarFormulario(pagina, conteudo, valor, no_campo, prefixo + wxString::FromUTF8(item.key()) + ".");
        }
        else {
            CriarTabela(pagina, conteudo, valor, no_campo, nome,
                Json::json_pointer(CaminhoJson(prefixo) + item.key()));
            titulo = TituloDaAba(tabelas.back());
        }
        pagina->SetSizer(conteudo);
        abas->AddPage(pagina, wxControl::EscapeMnemonics(titulo));
    }
    // So entra no sizer com as paginas prontas, para o tamanho ja contar com elas.
    if (abas) {
        sizer->Add(abas, 1, wxEXPAND | wxALL, 6);
        if (painel == m_rolagem) {
            m_abas = abas;
        }
    }
}

// A lista com "editavel" false e so para ver: quem inclui os itens e o programa.
static bool ListaEditavel(const Json& no)
{
    return Atributo(no, "editavel") != false;
}

void PanelJson::CriarTabela(wxWindow* painel, wxSizer* sizer, Json& lista, const Json& no, const wxString& nome,
    const Json::json_pointer& caminho)
{
    const Json& itens = lista; // so leitura: o [] de um JSON nao constante cria o campo que falta
    // Uma coluna para cada campo simples ou lookup, da estrutura e dos objetos da lista.
    std::vector<std::string> chaves;
    const auto adicionar = [&](const std::string& chave) {
        if (!Marcado(NoDoCampo(no, chave), "oculto") && Atributo(NoDoCampo(no, chave), "na_tabela") != false && std::find(chaves.begin(), chaves.end(), chave) == chaves.end()) {
            chaves.push_back(chave);
        }
    };
    const Json& descritos = Atributo(no, "campos");
    for (const auto& campo : descritos.items()) {
        const wxString tipo = TextoDoAtributo(campo.value(), "tipo");
        if ((tipo != "objeto" && tipo != "lista") || EhLookup(campo.value())) {
            adicionar(campo.key());
        }
    }
    for (const auto& item : itens) {
        if (!item.is_object()) {
            continue;
        }
        for (const auto& campo : item.items()) {
            if (!campo.value().is_structured()) {
                adicionar(campo.key());
            }
        }
    }
    // Itens que nao sao objetos, ou que so tem outros objetos, aparecem inteiros.
    const bool coluna_item = std::any_of(itens.begin(), itens.end(), [&](const Json& item) {
        return !item.is_object() || chaves.empty();
    });

    Grid* grid = new Grid(painel);
    grid->SetNomeArquivo(nome);
    const size_t indice = tabelas.size();
    tabelas.push_back({ &lista, &no, nome, caminho, grid, chaves, coluna_item, {}, {}, wxString(TextoDoAtributo(no, "campo_padrao")).utf8_string() });
    for (size_t i = 0; i < itens.size(); i++) {
        tabelas[indice].ids.push_back(proximo_id++);
    }
    tabelas[indice].posicao = TextoDoAtributo(no, "posicao").utf8_string();
    for (const std::string& chave : chaves) {
        if (tabelas[indice].imagem.empty() && TextoDoAtributo(NoDoCampo(no, chave), "tipo") == "imagem") {
            tabelas[indice].imagem = chave;
            tabelas[indice].miniatura = new Miniatura(painel, FromDIP(wxSize(180, ALTURA_TABELA_NA_ABA)));
        }
    }
    if (!descritos.empty() && ListaEditavel(no)) {
        CriarBotoesTabela(indice);
    }
    MostrarTabela(indice, -1);
    grid->SetMinSize(FromDIP(wxSize(300, painel == m_rolagem ? ALTURA_TABELA : ALTURA_TABELA_NA_ABA)));
    grid->Bind(wxEVT_GRID_CELL_LEFT_DCLICK, [this, indice](wxGridEvent& event) {
        AbrirItem(indice, event.GetRow());
    });
    if (!tabelas[indice].miniatura) {
        sizer->Add(grid->Janela(), 1, wxEXPAND | wxALL, 6);
        return;
    }
    grid->Bind(wxEVT_GRID_SELECT_CELL, [this, indice](wxGridEvent& event) {
        event.Skip();
        MostrarImagem(tabelas[indice], event.GetRow());
    });
    wxBoxSizer* lado_a_lado = new wxBoxSizer(wxHORIZONTAL);
    lado_a_lado->Add(grid->Janela(), 1, wxEXPAND);
    lado_a_lado->Add(tabelas[indice].miniatura, 0, wxEXPAND | wxLEFT, 6);
    sizer->Add(lado_a_lado, 1, wxEXPAND | wxALL, 6);
}

void PanelJson::CriarBotoesTabela(size_t indice)
{
    Tabela& tabela = tabelas[indice];
    const auto adicionar = [&](const wxString& rotulo, const wxArtID& icone, std::function<void(void)> funcao) {
        tabela.botoes.push_back(tabela.grid->AdicionarBotao(rotulo, icone, funcao, Grid::Painel::EmCima));
    };
    // As janelas abrem depois que o botao devolver o foco para a tabela. Sem poder
    // editar, os dois cliques abrem o item para consulta.
    adicionar("No&vo", wxART_NEW, [this, indice] {
        CallAfter([this, indice] { IncluirItem(indice); });
    });
    adicionar("E&ditar", wxART_EDIT, [this, indice] {
        CallAfter([this, indice] { AbrirItem(indice, tabelas[indice].grid->GetGridCursorRow()); });
    });
    adicionar("Exclui&r", wxART_DELETE, [this, indice] { ExcluirItem(indice); });
    if (!tabela.imagem.empty()) {
        adicionar("Incluir &Arquivos", wxART_FILE_OPEN, [this, indice] { EscolherImagens(indice); });
    }
    if (!tabela.posicao.empty()) {
        adicionar("Sub&ir", wxART_GO_UP, [this, indice] { MoverItem(indice, -1); });
        adicionar("De&scer", wxART_GO_DOWN, [this, indice] { MoverItem(indice, 1); });
    }
}

void PanelJson::MostrarImagem(const Tabela& tabela, int linha)
{
    if (tabela.miniatura) {
        const int item = ItemDaLinha(tabela, linha);
        tabela.miniatura->SetConteudo(item < 0 ? wxString() : TextoDoJson(Atributo(tabela.lista->at(item), tabela.imagem.c_str())));
    }
}

void PanelJson::ConferirImagem(const Tabela& tabela, const Json& item, int indice) const
{
    const auto tamanho = [](const wxString& imagem) {
        return ArquivoBanco::Eh(imagem) ? static_cast<size_t>(ArquivoBanco::Ler(imagem).bytes) : imagem.length() / 2;
    };
    const auto conteudo = [this](const wxString& imagem) { return ArquivoBanco::Eh(imagem) ? ler_arquivo(imagem) : imagem; };
    const wxString nova = TextoDoJson(Atributo(item, tabela.imagem.c_str()));
    if (nova.empty() || (ArquivoBanco::Eh(nova) && !ler_arquivo)) {
        return;
    }
    for (int i = 0; i < static_cast<int>(tabela.lista->size()); i++) {
        const wxString outra = TextoDoJson(Atributo(tabela.lista->at(i), tabela.imagem.c_str()));
        if (i == indice || tamanho(outra) != tamanho(nova) || (ArquivoBanco::Eh(outra) && !ler_arquivo)) { // so le do banco as do mesmo tamanho
            continue;
        }
        if (outra == nova || conteudo(outra).IsSameAs(conteudo(nova), false)) {
            const auto linha = std::find(tabela.linhas.begin(), tabela.linhas.end(), i);
            throw ERPException(linha == tabela.linhas.end() ? wxString::Format(L"Esta imagem já está em \"%s\".", tabela.nome) :
                wxString::Format(L"Esta imagem já está em \"%s\", na linha %d.", tabela.nome, static_cast<int>(linha - tabela.linhas.begin()) + 1));
        }
    }
}

void PanelJson::EscolherImagens(size_t indice)
{
    const Tabela& tabela = tabelas[indice];
    wxFileDialog dialogo(wxGetTopLevelParent(this), "Incluir arquivos", wxEmptyString, wxEmptyString,
        FileCtrl::Filtro(NoDoCampo(*tabela.no, tabela.imagem), tabela.nome), wxFD_OPEN | wxFD_FILE_MUST_EXIST | wxFD_MULTIPLE);
    if (dialogo.ShowModal() == wxID_OK) {
        wxArrayString arquivos;
        dialogo.GetPaths(arquivos);
        IncluirImagens(indice, arquivos);
    }
}

void PanelJson::IncluirImagens(const Json::json_pointer& caminho, const wxArrayString& arquivos)
{
    for (size_t i = 0; i < tabelas.size(); i++) {
        if (dados.contains(caminho) && tabelas[i].lista == &dados.at(caminho)) {
            IncluirImagens(i, arquivos);
        }
    }
}

void PanelJson::IncluirImagens(size_t indice, const wxArrayString& arquivos)
{
    Tabela& tabela = tabelas[indice];
    wxString falhas;
    int novo = -1;
    {
        const wxBusyCursor espera;
        for (const wxString& arquivo : arquivos) {
            try {
                Json item = ItemNovo(tabela);
                item[tabela.imagem] = ClassImagem::LerArquivo(arquivo).utf8_string();
                ConferirImagem(tabela, item, -1);
                novo = static_cast<int>(tabela.lista->size());
                tabela.lista->push_back(item);
                tabela.ids.push_back(proximo_id++);
            }
            catch (const ERPException& e) {
                falhas += (falhas.empty() ? "" : "\n\n") + wxFileNameFromPath(arquivo) + ": " + e.Mensagem();
            }
        }
    }
    if (novo >= 0) {
        AcertarPosicoes(tabela);
        MostrarTabela(indice, novo);
        MudouLista(indice);
    }
    if (!falhas.empty()) {
        throw ERPException(falhas);
    }
}

void PanelJson::AcertarPosicoes(Tabela& tabela)
{
    if (tabela.posicao.empty()) {
        return;
    }
    Json& itens = *tabela.lista;
    std::vector<int> ordem = OrdemDosItens(tabela);
    std::stable_partition(ordem.begin(), ordem.end(), [&](int item) { return !itens[item][tabela.posicao].is_null(); });
    for (size_t i = 0; i < ordem.size(); i++) {
        itens[ordem[i]][tabela.posicao] = i + 1;
    }
}

void PanelJson::MoverItem(size_t indice, int linhas)
{
    Tabela& tabela = tabelas[indice];
    const int linha = tabela.grid->GetGridCursorRow();
    const int item = ItemDaLinha(tabela, linha), vizinho = ItemDaLinha(tabela, linha + linhas);
    if (item < 0 || vizinho < 0) {
        return;
    }
    AcertarPosicoes(tabela); // duas iguais nao trocariam de lugar
    std::swap((*tabela.lista)[item][tabela.posicao], (*tabela.lista)[vizinho][tabela.posicao]);
    MostrarTabela(indice, item);
    MudouLista(indice);
}

std::vector<int> PanelJson::OrdemDosItens(const Tabela& tabela) const
{
    const Json& itens = *tabela.lista;
    std::vector<int> ordem(itens.size());
    std::iota(ordem.begin(), ordem.end(), 0);
    const std::vector<ClassEstrutura::Ordem> campos = ClassEstrutura::LerOrdem(*tabela.no);
    if (campos.empty()) {
        return ordem;
    }
    std::sort(ordem.begin(), ordem.end(), [&](int a, int b) {
        for (const ClassEstrutura::Ordem& campo : campos) {
            const Json& no = NoDoCampo(*tabela.no, campo.campo);
            const Json& valor_a = Atributo(itens[a], campo.campo.c_str());
            const Json& valor_b = Atributo(itens[b], campo.campo.c_str());
            int resultado = 0;
            if (Marcado(no, "chave_primaria") && (valor_a.is_null() || valor_b.is_null())) {
                resultado = static_cast<int>(valor_a.is_null()) - static_cast<int>(valor_b.is_null()); // o novo e o ultimo
            }
            else {
                resultado = JSONCtrlFactory::Comparar(valor_a, valor_b, no);
            }
            if (resultado != 0) {
                return campo.decrescente ? resultado > 0 : resultado < 0;
            }
        }
        return campos.back().decrescente ? a > b : a < b;
    });
    return ordem;
}

int PanelJson::ItemDaLinha(const Tabela& tabela, int linha) const
{
    return linha >= 0 && linha < static_cast<int>(tabela.linhas.size()) ? tabela.linhas[linha] : -1;
}

void PanelJson::MostrarTabela(size_t indice, int item_do_cursor)
{
    Tabela& tabela = tabelas[indice];
    tabela.linhas = OrdemDosItens(tabela);
    const Json& itens = *tabela.lista;
    DataSet dataset;
    if (tabela.coluna_item) {
        dataset.colunas.push_back({ tabela.nome, std::all_of(itens.begin(), itens.end(), [](const Json& item) { return item.is_number(); }) });
    }
    for (const auto& chave : tabela.chaves) {
        const auto valor = [&](const Json& item) -> const Json& { return Atributo(item, chave.c_str()); };
        const bool numerica = std::any_of(itens.begin(), itens.end(), [&](const Json& item) { return valor(item).is_number(); }) &&
            std::all_of(itens.begin(), itens.end(), [&](const Json& item) { return valor(item).is_null() || valor(item).is_number(); });
        const Json& no_campo = NoDoCampo(*tabela.no, chave);
        dataset.colunas.push_back({ wxString::FromUTF8(chave), JSONCtrlFactory::ColunaNumerica(no_campo, numerica),
            NomeDoCampo(no_campo, chave, wxEmptyString) });
    }
    for (const int item : tabela.linhas) {
        dataset.linhas.push_back(LinhaDaTabela(tabela, itens[item]));
    }
    AcumularColunas(tabela, dataset);
    tabela.grid->SetDados(dataset);
    std::vector<Grid::Soma> somas;
    for (const auto& chave : tabela.chaves) {
        const Json& no_campo = NoDoCampo(*tabela.no, chave);
        if (Marcado(no_campo, "soma")) {
            somas.push_back({ wxString::FromUTF8(chave), JSONCtrlFactory::TextoDaSoma(itens, chave, no_campo) });
        }
    }
    tabela.grid->SetSomas(somas);
    if (!itens.empty() && !dataset.colunas.empty()) {
        const auto posicao = std::find(tabela.linhas.begin(), tabela.linhas.end(), item_do_cursor);
        const int linha = posicao == tabela.linhas.end() ? 0 : static_cast<int>(posicao - tabela.linhas.begin());
        tabela.grid->SetGridCursor(linha, std::max(tabela.grid->GetGridCursorCol(), 0));
    }
    MostrarImagem(tabela, tabela.grid->GetGridCursorRow());
    if (tabela.imagem.empty()) {
        return;
    }
    wxWindow* pagina = tabela.miniatura->GetParent();
    wxNotebook* abas = dynamic_cast<wxNotebook*>(pagina->GetParent());
    const int aba = abas ? abas->FindPage(pagina) : wxNOT_FOUND; // ao criar, ainda nao esta la
    if (aba != wxNOT_FOUND) {
        abas->SetPageText(aba, wxControl::EscapeMnemonics(TituloDaAba(tabela)));
    }
}

wxString PanelJson::TituloDaAba(const Tabela& tabela)
{
    return tabela.imagem.empty() || tabela.lista->empty() ? tabela.nome : wxString::Format("%s (%zu)", tabela.nome, tabela.lista->size());
}

void PanelJson::AcumularColunas(const Tabela& tabela, DataSet& dataset) const
{
    const std::vector<ClassEstrutura::Acumular> acumular = ClassEstrutura::LerAcumular(*tabela.no);
    // Do fim para o comeco, para a posicao das outras colunas nao mudar.
    for (size_t chave = tabela.chaves.size(); chave-- > 0;) {
        for (size_t qual = acumular.size(); qual-- > 0;) {
            if (acumular[qual].campo != tabela.chaves[chave]) {
                continue;
            }
            std::vector<int> ordem = tabela.linhas;
            if (acumular[qual].decrescente) {
                std::reverse(ordem.begin(), ordem.end());
            }
            std::vector<wxString> textos = JSONCtrlFactory::TextosAcumulados(*tabela.lista, ordem, acumular[qual].campo,
                NoDoCampo(*tabela.no, acumular[qual].campo));
            if (acumular[qual].decrescente) {
                std::reverse(textos.begin(), textos.end());
            }
            const size_t coluna = chave + (tabela.coluna_item ? 1 : 0) + 1;
            // O nome guarda o ajuste da coluna, e nao pode ser o de um campo.
            const wxString nome = wxString::Format("%s.acumulado%s", wxString::FromUTF8(acumular[qual].campo),
                qual == 0 ? wxString() : wxString::Format("%zu", qual + 1));
            dataset.colunas.insert(dataset.colunas.begin() + coluna, { nome, true, acumular[qual].caption });
            for (size_t linha = 0; linha < dataset.linhas.size(); linha++) {
                dataset.linhas[linha].insert(dataset.linhas[linha].begin() + coluna, textos[linha]);
            }
        }
    }
}

std::vector<wxString> PanelJson::LinhaDaTabela(const Tabela& tabela, const Json& item) const
{
    std::vector<wxString> linha;
    if (tabela.coluna_item) {
        linha.push_back(!item.is_object() || tabela.chaves.empty() ? JSONCtrlFactory::TextoDaCelula(item, Atributo(*tabela.no, "item")) : wxString());
    }
    for (const auto& chave : tabela.chaves) {
        const bool tem = item.is_object() && item.contains(chave);
        linha.push_back(tem ? JSONCtrlFactory::TextoDaCelula(item[chave], NoDoCampo(*tabela.no, chave)) : wxString());
    }
    return linha;
}

std::vector<FrameJson*> PanelJson::ItensAbertos(void) const
{
    std::vector<FrameJson*> frames;
    for (const auto& aberto : itens_abertos) {
        FrameJson* frame = aberto.second.get();
        if (frame && !frame->IsBeingDeleted()) {
            frames.push_back(frame);
        }
    }
    return frames;
}

wxString PanelJson::CaminhoDaTabela(const Tabela& tabela) const
{
    for (const wxWindow* janela = tabela.grid; janela != this; janela = janela->GetParent()) {
        const auto ajuda = ajudas.find(janela);
        if (ajuda != ajudas.end()) {
            return ComBase(ajuda->second.caminho);
        }
    }
    return caminho_base;
}

void PanelJson::SetRegistro(const wxString& caminho)
{
    registro = caminho;
    if (!registro.empty()) {
        for (const Tabela& tabela : tabelas) {
            tabela.grid->SetRegistro(registro + "\\" + CaminhoDaTabela(tabela));
        }
    }
}

void PanelJson::AbrirItem(size_t indice_tabela, int linha)
{
    const Tabela& tabela = tabelas[indice_tabela];
    const int indice = ItemDaLinha(tabela, linha);
    if (indice < 0) {
        return;
    }
    const Json& item = (*tabela.lista)[indice];
    if (item.is_structured() && !item.empty()) { // outro valor ja aparece inteiro na tabela
        MostrarItem(indice_tabela, tabela.ids[indice], wxString::Format("%s - item %d", tabela.nome, linha + 1), item);
    }
}

Json PanelJson::ItemNovo(const Tabela& tabela) const
{
    Json no = *tabela.no; // o item e um objeto com os campos da lista
    no["tipo"] = "objeto";
    Json item = JSONCtrlFactory::ValorVazio(no, tabela.lista->empty() ? Json() : (*tabela.lista)[0]);
    ClassEstrutura::PorValoresIniciais(no, item);
    if (tabela.lista->empty()) {
        Json lista = Json::array({ item });
        ClassEstrutura::AcertarPadrao(lista, tabela.padrao); // o primeiro ja nasce padrao
        item = lista[0];
    }
    return item;
}

void PanelJson::IncluirItem(size_t indice_tabela)
{
    const Tabela& tabela = tabelas[indice_tabela];
    MostrarItem(indice_tabela, proximo_id++, tabela.nome + " - novo", ItemNovo(tabela));
}

void PanelJson::MostrarItem(size_t indice_tabela, int id, const wxString& titulo, const Json& item)
{
    const Tabela& tabela = tabelas[indice_tabela];
    wxWeakRef<FrameJson>& aberto = itens_abertos[id];
    if (aberto && !aberto->IsBeingDeleted()) {
        aberto->TrazerParaFrente();
        return;
    }
    try {
        Json preparado = item;
        if (funcoes_item.preparar && item.is_object()) {
            funcoes_item.preparar(tabela.caminho, preparado);
        }
        aberto = new FrameJson(wxGetTopLevelParent(this), titulo, preparado,
            item.is_object() ? *tabela.no : Atributo(*tabela.no, "item"),
            [this, indice_tabela, id](const Json& dados) {
                SalvarItem(indice_tabela, id, dados);
                return true;
            }, lookups);
        aberto->PermitirEdicao(edicao && ListaEditavel(*tabela.no));
        aberto->SetCaminho(CaminhoDaTabela(tabela) + "[]");
        aberto->SetRegistro(registro);
        aberto->SetBuscar(buscar);
        aberto->SetLerArquivo(ler_arquivo);
        aberto->SetEscCancela(true);
        aberto->SetFuncoesItem(funcoes_item);
        if (funcoes_item.aberto) {
            funcoes_item.aberto(tabela.caminho, aberto->Formulario());
        }
        aberto->Show();
        if (edicao) {
            aberto->FocarPrimeiroCampo();
        }
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}

void PanelJson::ExcluirItem(size_t indice_tabela)
{
    Tabela& tabela = tabelas[indice_tabela];
    const int linha = tabela.grid->GetGridCursorRow();
    const int indice = ItemDaLinha(tabela, linha);
    if (indice < 0) {
        return;
    }
    if (wxMessageBox(wxString::Format(L"Deseja excluir o item %d de \"%s\"?", linha + 1, tabela.nome),
            L"Confirmação", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    const auto aberto = itens_abertos.find(tabela.ids[indice]);
    if (aberto != itens_abertos.end() && aberto->second) {
        aberto->second->Destroy();
    }
    // O cursor fica na mesma linha ou, se era a ultima, na anterior.
    const int vizinho = ItemDaLinha(tabela, ItemDaLinha(tabela, linha + 1) < 0 ? linha - 1 : linha + 1);
    tabela.lista->erase(indice);
    tabela.ids.erase(tabela.ids.begin() + indice);
    ClassEstrutura::AcertarPadrao(*tabela.lista, tabela.padrao);
    AcertarPosicoes(tabela);
    MostrarTabela(indice_tabela, vizinho > indice ? vizinho - 1 : vizinho);
    MudouLista(indice_tabela);
}

void PanelJson::SalvarItem(size_t indice_tabela, int id, const Json& item)
{
    Tabela& tabela = tabelas[indice_tabela];
    Json& lista = *tabela.lista;
    const int linha = static_cast<int>(std::find(tabela.ids.begin(), tabela.ids.end(), id) - tabela.ids.begin());
    // A que ja estava repetida nao impede de mudar o resto do item.
    if (!tabela.imagem.empty() && (linha == static_cast<int>(lista.size()) || Atributo(lista[linha], tabela.imagem.c_str()) != Atributo(item, tabela.imagem.c_str()))) {
        ConferirImagem(tabela, item, linha);
    }
    if (linha == static_cast<int>(lista.size())) { // novo
        lista.push_back(item);
        tabela.ids.push_back(id);
    }
    else {
        const Json posicao = Atributo(lista[linha], tabela.posicao.c_str()); // pode ter mudado com a janela aberta
        lista[linha] = item;
        if (!tabela.posicao.empty()) {
            lista[linha][tabela.posicao] = posicao;
        }
    }
    AcertarPosicoes(tabela);
    if (!tabela.padrao.empty()) {
        ClassEstrutura::AcertarPadrao(lista, tabela.padrao, ClassEstrutura::EhPadrao(item, tabela.padrao) ? linha : -1);
    }
    MostrarTabela(indice_tabela, linha);
    MudouLista(indice_tabela);
}
