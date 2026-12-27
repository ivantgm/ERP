#include "FrameEstrutura.h"
#include <wx/display.h>
#include <wx/filename.h>
#include <wx/tokenzr.h>
#include <algorithm>
#include <iterator>

using Json = FrameEstrutura::Json;

enum Coluna {
    COL_CAMPO, COL_EXEMPLO, COL_CAPTION, COL_TIPO, COL_EDITAVEL, COL_REQUERIDO, COL_UNICO, COL_CHAVE, COL_AUTO, COL_CAIXA,
    COL_MASCARA, COL_PRECISAO, COL_MINIMO, COL_MAXIMO, COL_BANCO,
    COL_LOOKUP, COL_LARGURA, COL_NA_TABELA, TOTAL_COLUNAS
};

// Colunas de marcar.
static const struct { int coluna; const char* atributo; } MARCAS[] = {
    { COL_EDITAVEL, "editavel" }, { COL_REQUERIDO, "requerido" }, { COL_UNICO, "unico" },
    { COL_CHAVE, "chave_primaria" }, { COL_AUTO, "auto_incremento" },
    { COL_NA_TABELA, "na_tabela" }
};

// O que um campo de um lookup e na tela.
static const struct { const char* uso; const wchar_t* nome; } USOS[] = {
    { "", L"(não aparece)" }, { "chave", L"Chave" }, { "pesquisa", L"Pesquisa" }, { "leitura", L"Leitura" }
};

static const struct { const char* caixa; const char* nome; } CAIXAS[] = {
    { "", "AnyCase" }, { "upper", "Upper" }, { "lower", "Lower" }
};

// Os dois ultimos vem dos dados e nao podem ser escolhidos.
static const struct { const char* tipo; const wchar_t* nome; } TIPOS[] = {
    { "texto", L"Texto" }, { "cpf-cnpj", L"CPF/CNPJ" }, { "senha", L"Senha" }, { "arquivo", L"Arquivo" }, { "imagem", L"Imagem" }, { "inteiro", L"Inteiro" }, { "decimal", L"Decimal" }, { "data", L"Data" }, { "sim_nao", L"Sim/Não" },
    { "flags", L"Flag" }, { "lista_aberta", L"Lista aberta" }, { "lista_fechada", L"Lista fechada" }, { "objeto", L"Objeto" }, { "lista", L"Lista" }
};

// Onde gravar uma lista ou um objeto. O primeiro de cada um e o padrao.
struct Destino { const char* gravar; const wchar_t* nome; };
static const std::vector<Destino> DESTINOS_LISTA = {
    { "", L"(não gravar)" }, { "tabela", L"Outra tabela" }, { "blob", L"Campo blob" }
};
static const std::vector<Destino> DESTINOS_OBJETO = {
    { "", L"Na própria tabela" }, { "lookup", L"Outra tabela (lookup)" }, { "blob", L"Campo blob" }
};

static wxString NomeDoTipo(const std::string& tipo)
{
    for (const auto& item : TIPOS) {
        if (tipo == item.tipo) {
            return item.nome;
        }
    }
    return wxString::FromUTF8(tipo);
}

static std::string TipoDoNome(const wxString& nome)
{
    for (const auto& item : TIPOS) {
        if (nome == item.nome) {
            return item.tipo;
        }
    }
    return nome.utf8_string();
}

// Atributo vazio nao e gravado.
static void Definir(Json& no, const char* atributo, const wxString& valor)
{
    if (valor.empty()) {
        no.erase(atributo);
    }
    else {
        no[atributo] = valor.utf8_string();
    }
}

// As mascaras de "mascaras" aparecem na mesma celula, com este sinal entre elas.
static const wxString ENTRE_MASCARAS = " | ";

static wxString TextoDasMascaras(const Json& no)
{
    wxString texto = wxString::FromUTF8(no.value("mascara", ""));
    for (const std::string& mascara : no.value("mascaras", std::vector<std::string>())) {
        texto += (texto.empty() ? wxString() : ENTRE_MASCARAS) + wxString::FromUTF8(mascara);
    }
    return texto;
}

static void DefinirMascaras(Json& no, const wxString& texto)
{
    std::vector<std::string> mascaras;
    for (const wxString& mascara : wxStringTokenize(texto, "|")) {
        if (!mascara.Strip(wxString::both).empty()) {
            mascaras.push_back(mascara.Strip(wxString::both).utf8_string());
        }
    }
    no.erase("mascara");
    no.erase("mascaras");
    if (mascaras.size() == 1) {
        no["mascara"] = mascaras[0];
    }
    else if (!mascaras.empty()) {
        no["mascaras"] = mascaras;
    }
}

static void Definir(Json& no, const char* atributo, int valor)
{
    if (valor <= 0) {
        no.erase(atributo);
    }
    else {
        no[atributo] = valor;
    }
}

FrameEstrutura::FrameEstrutura(wxWindow* parent, const wxString& arquivo_dados, const Json& dados,
    std::shared_ptr<ClassDatabase> database)
    : FrameBasico(parent, wxID_ANY, wxFileName(ClassEstrutura::Arquivo(arquivo_dados)).GetFullName()),
    arquivo_dados(arquivo_dados),
    estrutura(dados, ClassEstrutura::Ler(arquivo_dados), wxFileName(arquivo_dados).GetName())
{
    wxPanel* fundo = new wxPanel(this);
    CriarGrid(fundo);

    wxBoxSizer* detalhes = new wxBoxSizer(wxHORIZONTAL);
    detalhes->Add(CriarOpcoes(fundo), 1, wxEXPAND | wxRIGHT, 8);
    detalhes->Add(CriarBanco(fundo), 1, wxEXPAND);

    m_lblHint = new wxStaticText(fundo, wxID_ANY, wxEmptyString);
    m_txtHint = new wxTextCtrl(fundo, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(-1, 38)), wxTE_MULTILINE);
    m_txtHint->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
        wxString hint = m_txtHint->GetValue();
        estrutura.SetTexto(linha_atual, "hint", hint.Trim().Trim(false));
        MarcarAlterado(true);
    });
    m_txtAjuda = new wxTextCtrl(fundo, wxID_ANY);
    m_txtAjuda->SetToolTip(L"Id da seção que o botão Mais ajuda abre, como \"usuarios\". Vazio, usa o do objeto, o da raiz ou o da tela.");
    m_txtAjuda->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
        estrutura.SetTexto(linha_atual, "ajuda", m_txtAjuda->GetValue().Strip(wxString::both));
        MarcarAlterado(true);
    });
    wxFlexGridSizer* ajuda = new wxFlexGridSizer(2, 2, 8);
    ajuda->AddGrowableCol(0);
    ajuda->Add(m_lblHint, 0, wxEXPAND);
    ajuda->Add(new wxStaticText(fundo, wxID_ANY, L"Seção do manual (Mais ajuda):"));
    ajuda->Add(m_txtHint, 0, wxEXPAND);
    ajuda->Add(m_txtAjuda, 0, wxEXPAND);

    m_btnSalvar = new wxButton(fundo, wxID_SAVE, "&Salvar");
    wxButton* fechar = new wxButton(fundo, wxID_CLOSE, "&Fechar");
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->Add(new wxStaticText(fundo, wxID_ANY, L"Dica: na máscara, 9 é um dígito, A é uma letra e * é qualquer caractere; separe duas ou mais com |. Precisão é quantas casas decimais aparecem; vazia, todas.\n"
        L"No lookup, chave busca exatamente o que foi digitado, pesquisa procura parte do texto e leitura só mostra. Largura é em caracteres; vazia, automática."),
        1, wxALIGN_CENTER_VERTICAL);
    m_btnSubir = new wxButton(fundo, wxID_ANY, "Su&bir");
    m_btnDescer = new wxButton(fundo, wxID_ANY, "&Descer");
    m_btnSubir->SetToolTip(L"Mostrar o campo antes do anterior, no lookup");
    m_btnDescer->SetToolTip(L"Mostrar o campo depois do próximo, no lookup");
    m_btnSubir->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Mover(-1); });
    m_btnDescer->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Mover(1); });
    botoes->Add(m_btnSubir, 0, wxLEFT, 8);
    botoes->Add(m_btnDescer, 0, wxLEFT | wxRIGHT, 8);
    botoes->Add(m_btnSalvar);
    botoes->Add(fechar, 0, wxLEFT, 8);

    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(m_grid, 1, wxEXPAND | wxALL, 8);
    principal->Add(ajuda, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
    principal->Add(detalhes, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
    principal->Add(botoes, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
    fundo->SetSizer(principal);

    m_grid->Bind(wxEVT_GRID_CELL_CHANGED, &FrameEstrutura::OnCelulaAlterada, this);
    m_grid->Bind(wxEVT_GRID_SELECT_CELL, [this](wxGridEvent& event) {
        if (event.GetRow() != linha_atual) {
            linha_atual = event.GetRow();
            MostrarHint();
            MostrarOpcoes();
            MostrarBanco();
        }
        event.Skip();
    });
    m_btnSalvar->Bind(wxEVT_BUTTON, &FrameEstrutura::OnSalvar, this);
    fechar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); });
    Bind(wxEVT_CLOSE_WINDOW, &FrameEstrutura::OnFecharJanela, this);

    // Estrutura nova ja pode ser salva, mesmo sem mexer em nada.
    MarcarAlterado(!wxFileName::FileExists(ClassEstrutura::Arquivo(arquivo_dados)));
    MostrarHint();
    SetDatabase(database);
    wxSize tamanho = FromDIP(wxSize(1540, 740));
    tamanho.DecTo(wxDisplay(parent).GetClientArea().GetSize());
    SetSize(tamanho);
    CentreOnParent();
}

wxSizer* FrameEstrutura::CriarOpcoes(wxWindow* painel)
{
    wxStaticBoxSizer* grupo = new wxStaticBoxSizer(wxVERTICAL, painel, L"Opções");
    wxWindow* caixa = grupo->GetStaticBox();
    m_lblOpcoes = new wxStaticText(caixa, wxID_ANY, wxEmptyString);
    m_txtOpcoes = new wxTextCtrl(caixa, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(-1, 90)), wxTE_MULTILINE);
    m_btnValores = new wxButton(caixa, wxID_ANY, "&Usar valores dos dados");
    wxBoxSizer* tabela = new wxBoxSizer(wxHORIZONTAL);
    const auto criar = [&](const wxString& texto, const std::string& nome) {
        wxComboBox* combo = new wxComboBox(caixa, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(80, -1)));
        tabela->Add(new wxStaticText(caixa, wxID_ANY, texto), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
        tabela->Add(combo, 1, wxRIGHT, nome == "exibir" ? 0 : 8);
        atributos_opcoes.push_back({ nome, combo });
    };
    criar("Tabela:", "tabela");
    criar("Valor:", "valor");
    criar("Exibir:", "exibir");
    for (const Atributo& atributo : atributos_opcoes) {
        atributo.combo->Bind(wxEVT_TEXT, [this, atributo](wxCommandEvent&) { OnTabelaOpcoesAlterada(atributo); });
    }

    grupo->Add(tabela, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 4);
    grupo->Add(m_lblOpcoes, 0, wxEXPAND | wxALL, 4);
    grupo->Add(m_txtOpcoes, 1, wxEXPAND | wxLEFT | wxRIGHT, 4);
    grupo->Add(m_btnValores, 0, wxALIGN_RIGHT | wxALL, 4);

    m_txtOpcoes->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { LerOpcoes(); });
    m_btnValores->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { PreencherOpcoes(); });
    return grupo;
}

wxSizer* FrameEstrutura::CriarBanco(wxWindow* painel)
{
    wxStaticBoxSizer* grupo = new wxStaticBoxSizer(wxVERTICAL, painel, "Banco de dados");
    wxWindow* caixa = grupo->GetStaticBox();
    wxFlexGridSizer* campos = new wxFlexGridSizer(4, FromDIP(wxSize(8, 4)));
    campos->AddGrowableCol(1, 1);
    campos->AddGrowableCol(3, 1);
    const auto rotulo = [&](const wxString& texto) {
        campos->Add(new wxStaticText(caixa, wxID_ANY, texto), 0, wxALIGN_CENTER_VERTICAL);
    };
    const auto criar = [&](const wxString& texto, const std::string& nome) {
        rotulo(texto);
        wxComboBox* combo = new wxComboBox(caixa, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(80, -1)));
        campos->Add(combo, 0, wxEXPAND);
        atributos.push_back({ nome, combo });
    };

    rotulo("Gravar em:");
    m_cmbGravar = new wxChoice(caixa, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(80, -1)));
    campos->Add(m_cmbGravar, 0, wxEXPAND);
    criar("Coluna:", "coluna");
    criar("Tabela:", "tabela");
    criar("Chave:", "chave");
    criar(L"Ligação:", "ligacao");
    criar("Exibir:", "exibir");
    for (const Atributo& atributo : atributos) {
        atributo.combo->Bind(wxEVT_TEXT, [this, atributo](wxCommandEvent&) { OnAtributoAlterado(atributo); });
    }

    m_lblBanco = new wxStaticText(caixa, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxST_NO_AUTORESIZE);
    wxButton* preencher = new wxButton(caixa, wxID_ANY, "&Preencher colunas");
    wxButton* reler = new wxButton(caixa, wxID_ANY, "&Reler tabelas");
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->Add(preencher);
    botoes->Add(reler, 0, wxLEFT, 8);
    grupo->Add(m_lblBanco, 0, wxEXPAND | wxALL, 4);
    grupo->Add(campos, 0, wxEXPAND | wxLEFT | wxRIGHT, 4);
    grupo->AddStretchSpacer();
    grupo->Add(botoes, 0, wxALIGN_RIGHT | wxALL, 4);

    m_cmbGravar->Bind(wxEVT_CHOICE, &FrameEstrutura::OnGravarAlterado, this);
    preencher->Bind(wxEVT_BUTTON, &FrameEstrutura::OnPreencherColunas, this);
    reler->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { LerTabelas(); });
    return grupo;
}

void FrameEstrutura::CriarGrid(wxWindow* painel)
{
    const auto& campos = estrutura.Campos();
    m_grid = new wxGrid(painel, wxID_ANY);
    m_grid->CreateGrid(static_cast<int>(campos.size()), TOTAL_COLUNAS);
    m_grid->SetTabBehaviour(wxGrid::Tab_Leave);
    m_grid->SetLabelFont(painel->GetFont()); // como no Grid
    m_grid->SetRowLabelSize(40);
    m_grid->SetColLabelSize(24);

    const struct { const wchar_t* titulo; int largura; } colunas[TOTAL_COLUNAS] = {
        { L"Campo", 170 }, { L"Exemplo", 110 }, { L"Caption", 130 }, { L"Tipo", 95 },
        { L"Editável", 55 }, { L"Requerido", 65 }, { L"Único", 45 }, { L"Chave", 45 }, { L"Auto inc.", 58 }, { L"Caixa", 65 },
        { L"Máscara", 105 }, { L"Precisão", 58 }, { L"Mín.", 40 }, { L"Máx.", 40 }, { L"Banco", 150 },
        { L"Lookup", 90 }, { L"Largura", 55 }, { L"Na tabela", 62 }
    };
    for (int coluna = 0; coluna < TOTAL_COLUNAS; coluna++) {
        m_grid->SetColLabelValue(coluna, colunas[coluna].titulo);
        m_grid->SetColSize(coluna, FromDIP(colunas[coluna].largura));
    }

    wxArrayString tipos;
    for (const auto& item : TIPOS) {
        if (std::string(item.tipo) != "objeto" && std::string(item.tipo) != "lista") {
            tipos.Add(item.nome);
        }
    }
    const wxColour bloqueado = wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE);
    for (int linha = 0; linha < static_cast<int>(campos.size()); linha++) {
        const bool simples = campos[linha].Simples();
        for (int coluna = 0; coluna < TOTAL_COLUNAS; coluna++) {
            if (coluna < COL_CAPTION || (!simples && coluna > COL_CAPTION && coluna != COL_BANCO)) {
                m_grid->SetReadOnly(linha, coluna);
                m_grid->SetCellBackgroundColour(linha, coluna, bloqueado);
            }
        }
        if (simples) {
            m_grid->SetCellEditor(linha, COL_TIPO, new wxGridCellChoiceEditor(tipos));
            for (const auto& marca : MARCAS) {
                m_grid->SetCellRenderer(linha, marca.coluna, new wxGridCellBoolRenderer());
                m_grid->SetCellEditor(linha, marca.coluna, new wxGridCellBoolEditor());
                m_grid->SetCellAlignment(linha, marca.coluna, wxALIGN_CENTRE, wxALIGN_CENTRE);
            }
            wxArrayString caixas;
            for (const auto& item : CAIXAS) {
                caixas.Add(item.nome);
            }
            m_grid->SetCellEditor(linha, COL_CAIXA, new wxGridCellChoiceEditor(caixas));
            wxArrayString usos;
            for (const auto& item : USOS) {
                usos.Add(item.nome);
            }
            m_grid->SetCellEditor(linha, COL_LOOKUP, new wxGridCellChoiceEditor(usos));
            for (int coluna : { COL_PRECISAO, COL_MINIMO, COL_MAXIMO, COL_LARGURA }) {
                m_grid->SetCellEditor(linha, coluna, new wxGridCellNumberEditor(0,
                    coluna == COL_PRECISAO ? static_cast<int>(ClassEstrutura::MAXIMO_PRECISAO) : 1000000));
                m_grid->SetCellAlignment(linha, coluna, wxALIGN_RIGHT, wxALIGN_CENTRE);
            }
        }
        MostrarLinha(linha);
    }
}

void FrameEstrutura::MostrarLinha(int linha)
{
    const ClassEstrutura::Campo& campo = estrutura.Campos()[linha];
    const Json& no = *campo.no;
    const auto tamanho = [&](const char* atributo) {
        const int valor = no.value(atributo, 0);
        return valor > 0 ? wxString::Format("%d", valor) : wxString();
    };
    m_grid->SetCellValue(linha, COL_CAMPO, campo.caminho);
    m_grid->SetCellValue(linha, COL_EXEMPLO, !campo.nos_dados ? wxString(L"(não está nos dados)") :
        campo.Tipo() == "senha" || campo.EhArquivo() ? wxString() : campo.exemplo);
    m_grid->SetCellValue(linha, COL_CAPTION, wxString::FromUTF8(no.value("caption", "")));
    m_grid->SetCellValue(linha, COL_TIPO, NomeDoTipo(campo.Tipo()));
    if (campo.Simples()) {
        const std::string tipo = campo.Tipo();
        const auto celula = [&](int coluna, bool usa, const wxString& valor) {
            m_grid->SetCellValue(linha, coluna, valor);
            m_grid->SetReadOnly(linha, coluna, !usa);
            m_grid->SetCellBackgroundColour(linha, coluna,
                usa ? m_grid->GetDefaultCellBackgroundColour() : wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE));
        };
        const auto marcado = [](bool valor) { return wxString(valor ? "1" : ""); };
        const bool texto = tipo == "texto";
        const bool pode_chave = estrutura.PodeSerChave(linha);
        const bool chave = pode_chave && no.value("chave_primaria", false);
        const bool auto_incremento = chave && tipo == "inteiro" && no.value("auto_incremento", false);
        const bool regra = !chave && tipo != "sim_nao"; // a chave ja e requerida e unica
        celula(COL_EDITAVEL, !auto_incremento, marcado(!auto_incremento && no.value("editavel", true)));
        celula(COL_REQUERIDO, regra, marcado(chave || (regra && no.value("requerido", false))));
        const bool unico = regra && tipo != "senha" && !campo.EhArquivo();
        celula(COL_UNICO, unico, marcado(chave || (unico && no.value("unico", false))));
        celula(COL_CHAVE, pode_chave, marcado(chave));
        celula(COL_AUTO, chave && tipo == "inteiro", marcado(auto_incremento));
        wxString caixa = texto ? CAIXAS[0].nome : "";
        for (const auto& item : CAIXAS) {
            if (texto && no.value("caixa", "") == item.caixa) {
                caixa = item.nome;
            }
        }
        celula(COL_CAIXA, texto, caixa);
        celula(COL_MASCARA, texto, texto ? TextoDasMascaras(no) : wxString());
        celula(COL_PRECISAO, tipo == "decimal", tipo == "decimal" ? tamanho("precisao") : wxString());
        const bool do_lookup = estrutura.EhCampoDeLookup(linha);
        const std::string uso = estrutura.UsoNoLookup(linha);
        wxString nome_do_uso;
        for (const auto& item : USOS) {
            if (do_lookup && uso == item.uso) {
                nome_do_uso = item.nome;
            }
        }
        celula(COL_LOOKUP, do_lookup, nome_do_uso);
        celula(COL_LARGURA, !uso.empty(), uso.empty() ? wxString() : tamanho("largura"));
        // A chave da tabela nunca entra no texto do lookup.
        const bool na_tabela = do_lookup && !ClassEstrutura::EhChaveDoLookup(*estrutura.Campos()[campo.pai].no, no);
        celula(COL_NA_TABELA, na_tabela, marcado(na_tabela && no.value("na_tabela", true)));
        m_grid->SetCellValue(linha, COL_MINIMO, tamanho("tamanho_minimo"));
        m_grid->SetCellValue(linha, COL_MAXIMO, tamanho("tamanho_maximo"));
    }

    const bool coluna_livre = campo.Simples() && estrutura.PodeMapear(linha);
    m_grid->SetCellValue(linha, COL_BANCO, ResumoBanco(linha));
    m_grid->SetReadOnly(linha, COL_BANCO, !coluna_livre);
    m_grid->SetCellBackgroundColour(linha, COL_BANCO,
        coluna_livre ? m_grid->GetDefaultCellBackgroundColour() : wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE));
}

void FrameEstrutura::MostrarLinhas(void)
{
    const wxGridUpdateLocker bloqueio(m_grid);
    for (int linha = 0; linha < m_grid->GetNumberRows(); linha++) {
        MostrarLinha(linha);
    }
}

void FrameEstrutura::HabilitarMover(void)
{
    m_btnSubir->Enable(estrutura.PodeMover(linha_atual, -1));
    m_btnDescer->Enable(estrutura.PodeMover(linha_atual, 1));
}

void FrameEstrutura::Mover(int passo)
{
    m_grid->DisableCellEditControl(); // aceita a celula que ainda esta em edicao
    if (!estrutura.PodeMover(linha_atual, passo)) {
        return;
    }
    estrutura.Mover(linha_atual, passo);
    MostrarLinhas(); // sem o atributo lookup, a ordem tambem muda o que cada um e
    m_grid->SetGridCursor(linha_atual + passo, m_grid->GetGridCursorCol());
    MarcarAlterado(true);
}

void FrameEstrutura::OnCelulaAlterada(wxGridEvent& event)
{
    const int linha = event.GetRow();
    const ClassEstrutura::Campo& campo = estrutura.Campos()[linha];
    Json& no = *campo.no;
    const wxString valor = m_grid->GetCellValue(linha, event.GetCol());
    switch (event.GetCol()) {
    case COL_CAPTION:
        no["caption"] = valor.utf8_string();
        break;
    case COL_TIPO:
        no["tipo"] = TipoDoNome(valor);
        MostrarOpcoes();
        if (linha == linha_atual && campo.TemOpcoes() && !no.contains("opcoes") && !no.contains("opcoes_tabela")) {
            PreencherOpcoes();
        }
        break;
    case COL_CHAVE:
        estrutura.SetChave(linha, valor == "1");
        MostrarLinhas(); // so um campo e a chave
        MostrarBanco();
        break;
    case COL_EDITAVEL:
    case COL_REQUERIDO:
    case COL_UNICO:
    case COL_AUTO:
        for (const auto& marca : MARCAS) {
            if (marca.coluna == event.GetCol()) {
                no[marca.atributo] = valor == "1";
            }
        }
        break;
    case COL_CAIXA:
        for (const auto& item : CAIXAS) {
            if (valor == item.nome) {
                Definir(no, "caixa", wxString(item.caixa));
            }
        }
        break;
    case COL_MASCARA:
        DefinirMascaras(no, valor);
        break;
    case COL_PRECISAO:
        Definir(no, "precisao", wxAtoi(valor));
        break;
    case COL_MINIMO:
        Definir(no, "tamanho_minimo", wxAtoi(valor));
        break;
    case COL_MAXIMO:
        Definir(no, "tamanho_maximo", wxAtoi(valor));
        break;
    case COL_BANCO:
        estrutura.SetBanco(linha, "coluna", valor);
        MostrarBanco();
        MostrarLinhas(); // pode ser a chave de um lookup
        break;
    case COL_LOOKUP:
        for (const auto& item : USOS) {
            if (valor == item.nome) {
                estrutura.SetUsoNoLookup(linha, item.uso);
            }
        }
        MostrarLinhas();
        break;
    case COL_LARGURA:
        Definir(no, "largura", wxAtoi(valor));
        break;
    case COL_NA_TABELA:
        if (valor == "1") {
            no.erase("na_tabela"); // e o padrao
        }
        else {
            no["na_tabela"] = false;
        }
        break;
    }
    MostrarLinha(linha);
    MarcarAlterado(true);
}

// Trocar os itens limpa o texto e avisaria como se o usuario tivesse apagado.
static void PreencherCombo(wxComboBox* combo, const wxArrayString& itens, const wxString& texto)
{
    const wxEventBlocker bloqueio(combo, wxEVT_TEXT);
    combo->Set(itens);
    combo->ChangeValue(texto);
}

void FrameEstrutura::MostrarHint(void)
{
    const ClassEstrutura::Campo& campo = estrutura.Campos()[linha_atual];
    m_lblHint->SetLabelText(wxString::Format(L"Hint de \"%s\", mostrado com F1 no campo:", campo.caminho));
    m_txtHint->ChangeValue(wxString::FromUTF8(campo.no->value("hint", "")));
    m_txtAjuda->ChangeValue(wxString::FromUTF8(campo.no->value("ajuda", "")));
}

// Uma opcao por linha: "SP=Sao Paulo", ou so "SP" quando os dois sao iguais.
// Nas flags, cada linha e o nome de um bit.
void FrameEstrutura::MostrarOpcoes(void)
{
    const ClassEstrutura::Campo& campo = estrutura.Campos()[linha_atual];
    const bool flags = campo.Tipo() == "flags";
    wxString texto;
    if (campo.TemOpcoes()) {
        for (const Json& opcao : campo.no->value("opcoes", Json::array())) {
            const wxString valor = wxString::FromUTF8(opcao.value("valor", ""));
            const wxString caption = wxString::FromUTF8(opcao.value("caption", ""));
            texto += (caption.empty() || caption == valor ? valor : valor + "=" + caption) + "\n";
        }
    }
    else if (flags) {
        for (const Json& nome : campo.no->value("flags", Json::array())) {
            texto += wxString::FromUTF8(nome.get<std::string>()) + "\n";
        }
    }
    m_txtOpcoes->ChangeValue(texto);
    for (const Atributo& atributo : atributos_opcoes) {
        const wxString tabela = estrutura.TabelaOpcoes(linha_atual, "tabela");
        PreencherCombo(atributo.combo,
            !campo.TemOpcoes() ? wxArrayString() : atributo.nome == "tabela" ? Tabelas() : Colunas(tabela),
            campo.TemOpcoes() ? estrutura.TabelaOpcoes(linha_atual, atributo.nome) : wxString());
    }
    HabilitarOpcoes();
}

void FrameEstrutura::HabilitarOpcoes(void)
{
    const ClassEstrutura::Campo& campo = estrutura.Campos()[linha_atual];
    const bool flags = campo.Tipo() == "flags";
    const bool da_tabela = campo.TemOpcoes() && !estrutura.TabelaOpcoes(linha_atual, "tabela").empty();
    for (const Atributo& atributo : atributos_opcoes) {
        atributo.combo->Enable(atributo.nome == "tabela" ? campo.TemOpcoes() : da_tabela);
    }
    m_txtOpcoes->Enable(flags || (campo.TemOpcoes() && !da_tabela));
    m_btnValores->Enable(campo.TemOpcoes() && !da_tabela && !campo.valores.empty());
    m_lblOpcoes->SetLabelText(
        da_tabela ? wxString::Format(L"As opções de \"%s\" vêm da tabela. Para digitar, apague a tabela.", campo.caminho) :
        flags ? wxString::Format(L"Flags de \"%s\": até 32, uma por linha. Linha vazia pula um bit.", campo.caminho) :
        campo.TemOpcoes() ? wxString::Format(L"Opções de \"%s\": informe a tabela ou digite uma por linha, valor ou valor=caption", campo.caminho) :
        wxString(L"Escolha um campo do tipo Lista aberta, Lista fechada ou Flag."));
}

void FrameEstrutura::PreencherOpcoes(void)
{
    wxString texto;
    for (const wxString& valor : estrutura.Campos()[linha_atual].valores) {
        wxString em_uma_linha = valor;
        em_uma_linha.Replace("\n", " ");
        texto += em_uma_linha + "\n";
    }
    m_txtOpcoes->ChangeValue(texto);
    LerOpcoes();
}

void FrameEstrutura::LerOpcoes(void)
{
    const ClassEstrutura::Campo& campo = estrutura.Campos()[linha_atual];
    const bool flags = campo.Tipo() == "flags";
    if (!flags && !campo.TemOpcoes()) {
        return;
    }
    Json itens = Json::array();
    for (wxString linha : wxStringTokenize(m_txtOpcoes->GetValue(), "\r\n", wxTOKEN_RET_EMPTY_ALL)) {
        linha.Trim().Trim(false);
        if (flags) {
            itens.push_back(linha.utf8_string());
        }
        else if (!linha.empty()) {
            wxString caption;
            const wxString valor = linha.BeforeFirst('=', &caption).Trim();
            caption.Trim(false);
            itens.push_back({ { "valor", valor.utf8_string() }, { "caption", (caption.empty() ? valor : caption).utf8_string() } });
        }
    }
    while (flags && !itens.empty() && itens.back() == "") {
        itens.erase(itens.size() - 1);
    }
    (*campo.no)[flags ? "flags" : "opcoes"] = itens;
    MarcarAlterado(true);
}

// Com a tabela informada, as opcoes digitadas ficam guardadas, mas nao valem.
void FrameEstrutura::OnTabelaOpcoesAlterada(const Atributo& atributo)
{
    wxString valor = atributo.combo->GetValue();
    valor.Trim().Trim(false);
    if (valor == estrutura.TabelaOpcoes(linha_atual, atributo.nome)) {
        return;
    }
    estrutura.SetTabelaOpcoes(linha_atual, atributo.nome, valor);
    if (atributo.nome == "tabela") {
        for (const Atributo& outro : atributos_opcoes) {
            if (outro.nome != "tabela") {
                PreencherCombo(outro.combo, Colunas(valor), outro.combo->GetValue());
            }
        }
        HabilitarOpcoes();
    }
    MarcarAlterado(true);
}

// ---- Banco

void FrameEstrutura::SetDatabase(std::shared_ptr<ClassDatabase> database)
{
    this->database = database;
    LerTabelas();
}

void FrameEstrutura::LerTabelas(void)
{
    tabelas.clear();
    if (database->Conectado()) {
        try {
            wxBusyCursor ampulheta;
            tabelas = database->GetEstrutura();
        }
        catch (const ERPException& e) {
            // Sem a lista ainda da para digitar os nomes.
            wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        }
    }
    AtualizarBancoNoGrid();
    MostrarOpcoes();
    MostrarBanco();
}

wxArrayString FrameEstrutura::Tabelas(void) const
{
    wxArrayString nomes;
    for (const TabelaInfo& info : tabelas) {
        nomes.Add(info.nome);
    }
    return nomes;
}

wxArrayString FrameEstrutura::Colunas(const wxString& tabela) const
{
    wxArrayString colunas;
    for (const TabelaInfo& info : tabelas) {
        if (info.nome.IsSameAs(tabela, false)) {
            for (const TabelaInfo::Campo& campo : info.campos) {
                colunas.Add(campo.nome);
            }
        }
    }
    return colunas;
}

wxArrayString FrameEstrutura::Sugestoes(const std::string& atributo) const
{
    if (atributo == "tabela") {
        return Tabelas();
    }
    // "coluna" fica na tabela do nivel de cima; as outras, na tabela do proprio campo.
    return Colunas(atributo == "coluna" ? estrutura.TabelaDoCampo(linha_atual) : estrutura.Banco(linha_atual, "tabela"));
}

// Texto da coluna Banco do grid. Nos campos simples e o nome da coluna.
wxString FrameEstrutura::ResumoBanco(int linha) const
{
    const auto banco = [&](const char* atributo) { return estrutura.Banco(linha, atributo); };
    const wxString gravar = banco("gravar");
    if (!estrutura.PodeMapear(linha)) {
        return wxEmptyString;
    }
    if (linha == 0) {
        return banco("tabela").empty() ? wxString() : "tabela " + banco("tabela");
    }
    if (gravar == "tabela") {
        return wxString::Format("tabela %s (%s)", banco("tabela"), banco("ligacao"));
    }
    if (gravar == "lookup") {
        return wxString::Format("lookup %s > %s.%s", banco("coluna"), banco("tabela"), banco("exibir"));
    }
    return gravar == "blob" ? "blob " + banco("coluna") : banco("coluna");
}

void FrameEstrutura::MostrarBanco(void)
{
    const ClassEstrutura::Campo& campo = estrutura.Campos()[linha_atual];
    const bool pode = estrutura.PodeMapear(linha_atual);
    const wxString gravar = estrutura.Banco(linha_atual, "gravar");
    HabilitarMover();

    m_cmbGravar->Clear();
    const bool escolhe = pode && linha_atual > 0 && !campo.Simples();
    if (escolhe) {
        for (const Destino& destino : campo.Tipo() == "lista" ? DESTINOS_LISTA : DESTINOS_OBJETO) {
            m_cmbGravar->Append(destino.nome);
            if (gravar == destino.gravar) {
                m_cmbGravar->SetSelection(m_cmbGravar->GetCount() - 1);
            }
        }
    }
    m_cmbGravar->Enable(escolhe);

    const std::vector<std::string> usados = estrutura.AtributosBanco(linha_atual);
    for (const Atributo& atributo : atributos) {
        const bool usado = std::find(usados.begin(), usados.end(), atributo.nome) != usados.end();
        PreencherCombo(atributo.combo, usado ? Sugestoes(atributo.nome) : wxArrayString(),
            usado ? estrutura.Banco(linha_atual, atributo.nome) : wxString());
        atributo.combo->Enable(usado);
    }

    m_lblBanco->SetLabelText(
        !pode ? L"Este campo vai junto com o blob, ou está em uma lista que não é gravada." :
        linha_atual == 0 ? L"Tabela do formulário. A chave é o campo marcado em Chave." :
        campo.Simples() ? L"Coluna em que o campo é gravado. Vazio: não é gravado." :
        gravar == "tabela" ? L"Ligação: coluna da tabela da lista que guarda a chave do registro dono." :
        gravar == "lookup" ? L"Coluna: guarda a chave da outra tabela. Exibir: coluna mostrada na pesquisa." :
        gravar == "blob" ? L"Tudo é gravado em JSON em uma única coluna." :
        campo.Tipo() == "lista" ? L"Escolha onde os itens da lista são gravados." :
        L"Os campos do objeto são colunas da mesma tabela.");
}

// Uma mudanca de tabela, ou de destino, vale para os campos dos niveis de baixo.
void FrameEstrutura::AtualizarBancoNoGrid(void)
{
    m_grid->DisableCellEditControl();
    wxGridUpdateLocker bloqueio(m_grid);
    for (int linha = 0; linha < m_grid->GetNumberRows(); linha++) {
        if (estrutura.Campos()[linha].Simples()) {
            m_grid->SetCellEditor(linha, COL_BANCO, new wxGridCellChoiceEditor(Colunas(estrutura.TabelaDoCampo(linha)), true));
        }
        MostrarLinha(linha);
    }
}

void FrameEstrutura::OnGravarAlterado(wxCommandEvent& event)
{
    const bool lista = estrutura.Campos()[linha_atual].Tipo() == "lista";
    const Destino& destino = (lista ? DESTINOS_LISTA : DESTINOS_OBJETO)[event.GetSelection()];
    estrutura.SetBanco(linha_atual, "gravar", destino.gravar);
    const std::vector<std::string> usados = estrutura.AtributosBanco(linha_atual);
    if (std::find(usados.begin(), usados.end(), "chave") != usados.end() && estrutura.Banco(linha_atual, "chave").empty()) {
        estrutura.SetBanco(linha_atual, "chave", "id"); // regra do sistema: toda tabela tem id
    }
    AtualizarBancoNoGrid();
    MostrarBanco();
    MarcarAlterado(true);
}

void FrameEstrutura::OnAtributoAlterado(const Atributo& atributo)
{
    wxString valor = atributo.combo->GetValue();
    valor.Trim().Trim(false);
    if (valor == estrutura.Banco(linha_atual, atributo.nome)) {
        return;
    }
    estrutura.SetBanco(linha_atual, atributo.nome, valor);
    if (atributo.nome == "tabela") {
        for (const Atributo& outro : atributos) {
            if (outro.combo->IsEnabled() && outro.nome != "tabela" && outro.nome != "coluna") {
                PreencherCombo(outro.combo, Sugestoes(outro.nome), outro.combo->GetValue());
            }
        }
        AtualizarBancoNoGrid();
    }
    else {
        MostrarLinhas(); // a chave de um lookup muda os campos dele
    }
    MarcarAlterado(true);
}

void FrameEstrutura::OnPreencherColunas(wxCommandEvent& event)
{
    if (estrutura.Banco(0, "tabela").empty()) {
        wxMessageBox(L"Informe primeiro a tabela do formulário, na linha (raiz).", L"Atenção", wxOK | wxICON_INFORMATION, this);
        return;
    }
    m_grid->DisableCellEditControl(); // aceita a celula que ainda esta em edicao
    const int total = estrutura.PreencherColunas(tabelas);
    AtualizarBancoNoGrid();
    MostrarBanco();
    if (total > 0) {
        MarcarAlterado(true);
    }
    else {
        wxMessageBox(L"Nenhuma coluna vazia tem o nome de um campo.", L"Atenção", wxOK | wxICON_INFORMATION, this);
    }
}

void FrameEstrutura::MarcarAlterado(bool alterado)
{
    this->alterado = alterado;
    m_btnSalvar->Enable(alterado);
}

void FrameEstrutura::OnSalvar(wxCommandEvent& event)
{
    m_grid->DisableCellEditControl(); // aceita a celula que ainda esta em edicao
    try {
        GravarJson(ClassEstrutura::Arquivo(arquivo_dados), estrutura.Concluir());
        MarcarAlterado(false);
        AtualizarBancoNoGrid(); // o que nao vale mais saiu da estrutura
        const wxArrayString pendencias = estrutura.PendenciasBanco();
        if (!pendencias.empty()) {
            wxString texto = L"A estrutura foi salva, mas o mapeamento com o banco ainda não está completo:\n";
            for (size_t i = 0; i < pendencias.size() && i < 10; i++) {
                texto += "\n" + pendencias[i];
            }
            if (pendencias.size() > 10) {
                texto += wxString::Format("\n... e mais %d", static_cast<int>(pendencias.size()) - 10);
            }
            wxMessageBox(texto, L"Atenção", wxOK | wxICON_INFORMATION, this);
        }
        MostrarBanco();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}

void FrameEstrutura::OnFecharJanela(wxCloseEvent& event)
{
    m_grid->DisableCellEditControl();
    if (event.CanVeto() && alterado && wxMessageBox(L"Deseja fechar sem salvar a estrutura?", L"Confirmação",
            wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
        event.Veto();
        return;
    }
    event.Skip();
}
