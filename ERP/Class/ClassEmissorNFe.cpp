#include "ClassEmissorNFe.h"
#include "ClassEventoNFe.h"
#include "ClassInutilizacao.h"
#include "ClassNFCe.h"
#include "ClassNFe.h"
#include "ClassNotaDevolucao.h"
#include "ClassNotaFiscal.h"
#include "ClassXmlNFe.h"
#include "Util.h"
#include <algorithm>
#include <map>

static const char* const NAMESPACE = "http://www.portalfiscal.inf.br/nfe";

static bool Um(int codigo, std::initializer_list<int> opcoes)
{
    return std::find(opcoes.begin(), opcoes.end(), codigo) != opcoes.end();
}

wxString ClassEmissorNFe::Edicao(const ClassDatabase& database)
{
    return "u_edit = " + (database.Usuario() ? wxString::Format("%lld", database.Usuario()) : wxString("NULL")) + ", ts_edit = " + database.SqlAgora();
}

ClassEmissorNFe::Dados ClassEmissorNFe::Ler(const wxString& nota) const
{
    const DataSet dados = database.Execute("SELECT id, situacao, id_empresa, modelo, chave, serie, numero, ambiente, forma_emissao, "
        "ts_contingencia, motivo_contingencia, id_substituta, id_devolucao FROM nota_fiscal "
        "WHERE u_delete IS NULL AND id = " + database.Escapar(nota));
    if (dados.linhas.empty()) {
        throw ERPException(L"A nota não foi encontrada. Ela pode ter sido excluída.");
    }
    const std::vector<wxString>& linha = dados.linhas[0];
    return { linha[0], linha[1], linha[2], linha[3], linha[4], linha[5], linha[6], linha[7], linha[8], linha[9], linha[10], linha[11], linha[12] };
}

void ClassEmissorNFe::ConferirEmpresa(const Dados& dados) const
{
    const wxString nome = dados.EhNFCe() ? "NFC-e" : "NF-e";
    if (database.Execute("SELECT 1 FROM empresa WHERE " + wxString(dados.EhNFCe() ? "utiliza_nfce" : "utiliza_nfe") + " = 1 AND id_pessoa = " +
            database.Escapar(dados.empresa)).linhas.empty()) {
        throw ERPException(wxString::Format(L"A empresa da nota não emite %s. Se ela emite, marque Utiliza %s na aba Emissão de notas do cadastro dela.",
            nome, nome));
    }
}

ClassEmissorNFe::Resultado ClassEmissorNFe::Emitir(const wxString& nota)
{
    Dados dados = Ler(nota);
    if (dados.situacao == "A" || dados.situacao == "C") {
        throw ERPException(dados.situacao == "A" ? L"Esta nota já foi autorizada." : L"Esta nota foi cancelada.");
    }
    if (!dados.substituta.empty()) { // a venda esta em outra nota
        const Dados nova = Ler(dados.substituta);
        if (nova.situacao != "A" && nova.situacao != "C") {
            return Emitir(nova.id);
        }
        if (dados.situacao != "E") {
            throw ERPException(L"A " + dados.Operacao() + L" desta nota já está na " + nova.Nome() + L", emitida em contingência.");
        }
        return { false, Resolver(dados, nova).mensagem };
    }
    ConferirEmpresa(dados);
    ClassSefaz sefaz(database, dados.empresa, dados.modelo, executor);
    if (dados.situacao == "T") {
        return Enviar(dados, sefaz, LerXML(database, dados.id).xml);
    }
    if (dados.situacao == "E") {
        sefaz.Contingencia(dados.NaSVC());
        return Consultar(dados, sefaz, LerXML(database, dados.id).xml, true);
    }
    Resultado da_anterior;
    if (!dados.EhNFCe() && !ConferirAnterior(dados, sefaz, da_anterior)) {
        return da_anterior;
    }
    if (!dados.SemSefaz()) {
        dados.forma = "1"; // a rejeitada pela SVC pode sair pelo estado
    }
    const std::string nfe = Preparar(dados, sefaz);
    return Enviar(dados, sefaz, nfe);
}

// ---- Sem a Sefaz

wxString ClassEmissorNFe::Motivo(const wxString& digitado) const
{
    const wxString motivo = ClassXmlNFe::Limpar(digitado);
    if (motivo.length() < 15 || motivo.length() > 255) {
        throw ERPException(L"O motivo da contingência precisa ter de 15 a 255 letras.");
    }
    return motivo;
}

wxString ClassEmissorNFe::EmitirSemSefaz(const wxString& nota, const wxString& motivo)
{
    Dados dados = Ler(nota);
    if (!dados.EhNFCe()) {
        throw ERPException(L"Só a NFC-e pode ser emitida sem a autorização da Sefaz.");
    }
    if (dados.SemSefaz() || !dados.substituta.empty() || (dados.situacao != "R" && dados.situacao != "J" && dados.situacao != "E")) {
        throw ERPException(L"Esta nota já foi emitida.");
    }
    dados.motivo = Motivo(motivo);
    ConferirEmpresa(dados);
    const ClassSefaz sefaz(database, dados.empresa, dados.modelo);
    wxString fuso;
    dados.contingencia = ClassNFe::Agora(sefaz.UF(), fuso).FormatISOCombined(' ');
    dados.forma = "9";
    if (dados.situacao != "E") {
        Preparar(dados, sefaz);
        return dados.id;
    }
    const wxString anterior = dados.id;
    dados.id = Copiar(dados);
    dados.chave = dados.numero = dados.serie = wxString();
    try {
        Preparar(dados, sefaz);
    }
    catch (const ERPException&) { // fica como estava
        DesfazerCopia(anterior, dados.id);
        throw;
    }
    return dados.id;
}

void ClassEmissorNFe::DesfazerCopia(const wxString& anterior, const wxString& copia)
{
    Transacao transacao(database);
    ClassNotaDevolucao(database).NotaCopiada(copia, anterior);
    ClassNotaFiscal(database).DevolverNumero(copia);
    database.Execute("UPDATE nota_fiscal SET id_substituta = NULL WHERE id = " + anterior);
    database.Execute("UPDATE nota_fiscal SET u_delete = " + wxString::Format("%lld", database.Usuario()) + ", ts_delete = " + database.SqlAgora() +
        " WHERE id = " + copia);
    transacao.Confirmar();
}

ClassEmissorNFe::SVC ClassEmissorNFe::ConsultarSVC(const wxString& nota)
{
    const Dados dados = Ler(nota);
    ClassSefaz sefaz(database, dados.empresa, dados.modelo, executor);
    sefaz.Contingencia(true);
    const ClassSefaz::Resposta resposta = sefaz.Status();
    return { resposta.cstat == 107, ClassSefaz::NomeSVC(ClassSefaz::FormaSVC(sefaz.UF())), resposta.Texto() };
}

ClassEmissorNFe::Resultado ClassEmissorNFe::EmitirNaSVC(const wxString& nota, const wxString& motivo)
{
    Dados dados = Ler(nota);
    if (dados.EhNFCe()) {
        throw ERPException(L"A SVC só atende a NF-e.");
    }
    if (dados.situacao == "E" && dados.NaSVC()) {
        throw ERPException(L"Esta nota já foi enviada para a contingência. Clique em Emitir, para o ERP consultar.");
    }
    if (!dados.substituta.empty() || (dados.situacao != "R" && dados.situacao != "J" && dados.situacao != "E")) {
        throw ERPException(L"Esta nota já foi emitida.");
    }
    dados.motivo = Motivo(motivo);
    ConferirEmpresa(dados);
    ClassSefaz sefaz(database, dados.empresa, dados.modelo, executor);
    sefaz.Contingencia(true);
    wxString fuso;
    dados.contingencia = ClassNFe::Agora(sefaz.UF(), fuso).FormatISOCombined(' ');
    dados.forma = wxString::Format("%d", ClassSefaz::FormaSVC(sefaz.UF()));
    wxString anterior;
    if (dados.situacao == "E") {
        anterior = dados.id;
        dados.id = Copiar(dados);
        dados.chave = dados.numero = dados.serie = wxString();
        dados.situacao = "R";
    }
    std::string nfe;
    try {
        nfe = Preparar(dados, sefaz);
    }
    catch (const ERPException&) {
        if (!anterior.empty()) {
            DesfazerCopia(anterior, dados.id);
        }
        throw;
    }
    Resultado resultado = Enviar(dados, sefaz, nfe);
    resultado.nota = dados.id;
    if (!anterior.empty() && Ler(dados.id).situacao == "R") { // nada foi processado, e a primeira ainda pode ser resolvida sozinha
        DesfazerCopia(anterior, dados.id);
        resultado.nota = anterior;
    }
    return resultado;
}

// A Sefaz pode ter recebido a primeira, e por isso a nova precisa de outro numero.
wxString ClassEmissorNFe::Copiar(const Dados& dados)
{
    using Json = ClassCadastro::Json;
    ClassCadastro cadastro("nota_fiscal", database);
    Json copia = cadastro.Ler(dados.id);
    if (dados.EhNFCe() && TextoDoJson(copia.at("data_emissao")).Left(10) != dados.contingencia.Left(10)) {
        throw ERPException(L"Esta nota é de outro dia. Clique em Emitir, para o ERP consultar a Sefaz.");
    }
    copia["id"] = nullptr;
    copia["situacao"] = "R";
    copia["serie"] = copia["numero"] = nullptr;
    for (auto& campo : copia.at("autorizacao").items()) {
        campo.value() = campo.value().is_array() ? Json::array() : Json();
    }
    for (Json* lista : { &copia.at("itens"), &copia.at("pagamentos"), &copia.at("referencias"), &copia.at("transporte").at("volumes") }) {
        for (Json& linha : *lista) {
            linha["id"] = nullptr;
        }
    }
    wxString nova;
    cadastro.Incluir(copia, [&](const Json& gravada) {
        nova = cadastro.Chave(gravada);
        if (database.Execute("UPDATE nota_fiscal SET id_substituta = " + nova + ", " + Edicao(database) + " WHERE situacao = 'E' AND id_substituta IS NULL "
                "AND id = " + dados.id).linhas_afetadas != 1) {
            throw ERPException(L"A nota mudou de situação enquanto estava na tela. Abra de novo.");
        }
        ClassNotaDevolucao(database).NotaCopiada(dados.id, nova);
    });
    return nova;
}

std::vector<ClassEmissorNFe::Contingencia> ClassEmissorNFe::EmContingencia(ClassDatabase& database)
{
    std::vector<Contingencia> notas;
    std::map<wxString, wxString> estados; // de cada empresa
    for (const std::vector<wxString>& l : database.Execute("SELECT id, numero, dest_nome, v_total, ts_contingencia, situacao, id_empresa FROM nota_fiscal "
            "WHERE u_delete IS NULL AND modelo = 65 AND forma_emissao = 9 AND ts_contingencia IS NOT NULL AND chave IS NOT NULL AND situacao IN ('T', 'J') ORDER BY id").linhas) {
        const auto [estado, nova] = estados.insert({ l[6], wxString() });
        if (nova) {
            estado->second = ClassSefaz::LerUF(database, l[6]);
        }
        Contingencia nota = { l[0], "NFC-e " + l[1], l[2], l[3], l[4], ClassNFCe::Prazo(estado->second, l[4]) };
        wxString fuso;
        nota.vencida = nota.prazo < ClassNFe::Agora(estado->second, fuso);
        nota.rejeitada = l[5] == "J";
        notas.push_back(nota);
    }
    std::stable_sort(notas.begin(), notas.end(), [](const Contingencia& a, const Contingencia& b) { return a.prazo < b.prazo; });
    return notas;
}

ClassEmissorNFe::Alerta ClassEmissorNFe::Avisar(ClassDatabase& database)
{
    const std::vector<Contingencia> notas = EmContingencia(database);
    if (notas.empty()) {
        return {};
    }
    const size_t vencidas = std::count_if(notas.begin(), notas.end(), [](const Contingencia& nota) { return nota.vencida; });
    const size_t rejeitadas = std::count_if(notas.begin(), notas.end(), [](const Contingencia& nota) { return nota.rejeitada; });
    const wxString prazo = ClassNFCe::PrazoNaTela(notas[0].prazo);
    wxString texto = wxString::Format(L"Há %zu NFC-e em contingência sem a autorização da Sefaz. ", notas.size());
    if (notas.size() == 1) {
        texto += (vencidas ? L"O prazo venceu em " : L"O prazo vai até ") + prazo + ".";
    }
    else {
        texto += vencidas == notas.size() ? wxString(L"O prazo de todas já venceu.") : vencidas ? wxString::Format(L"O prazo de %zu já venceu.", vencidas) :
            L"O primeiro prazo vai até " + prazo + ".";
    }
    if (rejeitadas) {
        texto += notas.size() == 1 ? wxString(L" Ela foi rejeitada.") : wxString::Format(rejeitadas == 1 ? L" %zu foi rejeitada." : L" %zu foram rejeitadas.", rejeitadas);
    }
    return { texto, vencidas > 0 };
}

std::vector<wxString> ClassEmissorNFe::Pendentes(ClassDatabase& database)
{
    std::vector<wxString> notas;
    for (const std::vector<wxString>& linha : database.Execute("SELECT id FROM nota_fiscal WHERE u_delete IS NULL AND situacao = 'T' ORDER BY id").linhas) {
        notas.push_back(linha[0]);
    }
    return notas;
}

ClassEmissorNFe::Resultado ClassEmissorNFe::Transmitir(void)
{
    const std::vector<wxString> notas = Pendentes(database);
    int autorizadas = 0;
    wxString problemas;
    for (const wxString& nota : notas) {
        const Dados dados = Ler(nota);
        Resultado resultado;
        try {
            resultado = Emitir(nota);
        }
        catch (const ERPException& e) { // as outras podem ser de outra empresa
            resultado.mensagem = e.Mensagem();
        }
        if (!resultado.autorizada) {
            problemas += "\n\n" + dados.Nome() + ": " + resultado.mensagem;
        }
        autorizadas += resultado.autorizada ? 1 : 0;
        if (resultado.sem_sefaz) {
            break;
        }
    }
    return { problemas.empty(), wxString::Format(L"Notas em contingência autorizadas pela Sefaz: %d de %zu.", autorizadas, notas.size()) + problemas };
}

std::vector<wxString> ClassEmissorNFe::PorConferir(ClassDatabase& database)
{
    std::vector<wxString> notas;
    for (const std::vector<wxString>& linha : database.Execute("SELECT n.id FROM nota_fiscal n JOIN nota_fiscal s ON s.id = n.id_substituta "
            "WHERE n.u_delete IS NULL AND ((n.situacao = 'E' AND s.situacao IN ('A', 'C')) OR (n.situacao = 'A' AND s.situacao = 'A')) ORDER BY n.id").linhas) {
        notas.push_back(linha[0]);
    }
    return notas;
}

ClassEmissorNFe::Resultado ClassEmissorNFe::Conferir(void)
{
    Resultado todas = { true, wxString() };
    for (const wxString& nota : PorConferir(database)) {
        const Dados dados = Ler(nota);
        Resultado resultado;
        try {
            resultado = Resolver(dados, Ler(dados.substituta));
        }
        catch (const ERPException& e) { // as outras podem ser de outra empresa
            resultado.mensagem = dados.Nome() + ": " + e.Mensagem();
        }
        todas.mensagem += (todas.mensagem.empty() ? "" : "\n\n") + resultado.mensagem;
        todas.autorizada = todas.autorizada && resultado.autorizada;
        if (resultado.sem_sefaz) {
            break;
        }
    }
    return todas.mensagem.empty() ? Resultado{ true, L"Não há nenhuma nota para conferir." } : todas;
}

void ClassEmissorNFe::NaoChegou(const Dados& dados, ClassSefaz::Resposta resposta, const Dados& nova)
{
    resposta.xmotivo = L"Não chegou na Sefaz. A " + dados.Operacao() + L" está na " + nova.Nome() + L", emitida no lugar desta.";
    Transacao transacao(database);
    long numero = 0;
    if (dados.numero.ToLong(&numero)) {
        ClassInutilizacao::Abandonar(database, { dados.empresa, dados.modelo, dados.ambiente, dados.serie }, numero,
            L"A nota ficou sem resposta, não chegou na Sefaz, e a " + dados.Operacao() + L" foi emitida em outra");
    }
    Mudar(dados, "J", resposta, ", numero = NULL, chave = NULL");
    transacao.Confirmar();
}

bool ClassEmissorNFe::ConferirAnterior(const Dados& nova, ClassSefaz& sefaz, Resultado& resultado)
{
    for (const std::vector<wxString>& linha : database.Execute("SELECT id FROM nota_fiscal WHERE u_delete IS NULL AND situacao = 'E' AND id_substituta = " +
            nova.id).linhas) {
        const Dados anterior = Ler(linha[0]);
        const ClassSefaz::Resposta resposta = sefaz.Consultar(anterior.chave, anterior.id);
        if (Um(resposta.cstat, { 100, 150 })) {
            const Resultado achada = Autorizada(anterior, LerXML(database, anterior.id).xml, ClassSefaz::Elemento(resposta.xml, "protNFe"));
            ClassNotaFiscal(database).SoltarAnterior(nova.id);
            if (!nova.devolucao.empty()) { // a devolucao foi com a primeira
                resultado = { false, L"A nota desta devolução, que tinha ficado sem resposta, já estava autorizada.\n\n" + achada.mensagem + L"\n\nEsta é uma cópia dela, e não foi enviada. "
                    L"Exclua esta nota." };
                return false;
            }
            resultado = { false, anterior.Nome() + L", que tinha ficado sem resposta, foi autorizada. Esta nota é uma cópia dela, para a mesma venda, e não "
                L"foi enviada. Exclua esta nota, a não ser que a venda precise mesmo de outra." };
            return false;
        }
        if (Um(resposta.cstat, { 101, 151, 155 })) {
            Cancelada(anterior, resposta);
        }
        else if (resposta.cstat == 217) {
            NaoChegou(anterior, resposta, nova);
        }
        else {
            resultado = { false, L"Esta nota está no lugar da " + anterior.Nome() + L", que ficou sem resposta, e a Sefaz ainda não diz se autorizou a "
                L"primeira. Nada foi enviado.\n\n" + resposta.Texto(), true };
            return false;
        }
    }
    return true;
}

ClassEmissorNFe::Resultado ClassEmissorNFe::Resolver(const Dados& anterior, const Dados& nova)
{
    if (anterior.situacao != "A") {
        ClassSefaz sefaz(database, anterior.empresa, anterior.modelo, executor);
        const ClassSefaz::Resposta resposta = sefaz.Consultar(anterior.chave, anterior.id);
        if (Um(resposta.cstat, { 101, 151, 155 })) {
            return { true, anterior.Nome() + L" já está cancelada na Sefaz." + Cancelada(anterior, resposta) };
        }
        if (resposta.cstat == 217) {
            NaoChegou(anterior, resposta, nova);
            return { true, anterior.Nome() + L", que tinha ficado sem resposta, não chegou na Sefaz, e o número dela ficou sem uso." };
        }
        if (!Um(resposta.cstat, { 100, 150 })) {
            return { false, anterior.Nome() + L" ainda está sem resposta. Confira de novo mais tarde.\n\n" + resposta.Texto(), !resposta.erro.empty() };
        }
        Autorizada(anterior, LerXML(database, anterior.id).xml, ClassSefaz::Elemento(resposta.xml, "protNFe"));
        if (nova.situacao == "C" && !anterior.EhNFCe()) {
            ClassNotaFiscal(database).SoltarAnterior(nova.id);
            if (!anterior.devolucao.empty()) {
                return { true, anterior.Nome() + L", que tinha ficado sem resposta, estava autorizada. O ERP não cancelou, porque a " + nova.Nome() + L", que ficou no lugar dela, já está "
                    L"cancelada. A devolução de compra " + anterior.devolucao + L" também está, e a mercadoria não saiu: cancele essa nota logo, porque o prazo é curto." };
            }
            return { true, anterior.Nome() + L", que tinha ficado sem resposta, estava autorizada. O ERP não cancelou, porque a " + nova.Nome() +
                L", que ficou no lugar dela, já está cancelada. Se a venda não aconteceu, cancele essa nota também." };
        }
    }
    const ClassEventoNFe::Resultado cancelada = ClassEventoNFe(database, executor).Enviar(anterior.id, ClassEventoNFe::Tipo::Cancelamento,
        anterior.Operacao().Capitalize() + L" em duplicidade: esta nota ficou sem resposta, e a " + anterior.Operacao() + L" foi emitida em contingência");
    return { cancelada.registrado, anterior.Nome() + (cancelada.registrado ? wxString(L", que tinha ficado sem resposta, estava autorizada, e o ERP cancelou.") :
        L", que tinha ficado sem resposta, está autorizada, e precisa ser cancelada, porque a " + anterior.Operacao() + L" ficou em duas notas. O ERP tentou, e não conseguiu. "
        L"Tente de novo logo, porque a Sefaz só aceita o cancelamento por um tempo. Se o prazo já passou, fale com o contador.\n\n" + cancelada.mensagem) };
}

// ---- Antes do envio

// Um numero so e novo se a nota ainda nao tem, se ela ou a empresa mudou a serie, o ambiente, o modelo ou quem emite, ou se o
// numero ja foi resolvido como sem uso, como na nota que foi excluida e restaurada.
void ClassEmissorNFe::Numerar(Dados& dados, const ClassSefaz& sefaz)
{
    if (dados.chave.length() == 44 && dados.chave[34] == '9') { // o cliente ja tem uma impressa com ele
        return;
    }
    const wxString empresa = database.Escapar(dados.empresa), ambiente = wxString::Format("%d", sefaz.Ambiente());
    const wxString ultimo = dados.EhNFCe() ? "numero_ult_nfce" : "numero_ult_nfe", da_serie = dados.EhNFCe() ? "serie_nfce" : "serie_nfe";
    // O update vem antes, para travar a empresa ate o fim da transacao: duas notas nao pegam o mesmo numero.
    database.Execute("UPDATE empresa SET " + ultimo + " = COALESCE(" + ultimo + ", 0) + 0, " + da_serie + " = COALESCE(" + da_serie +
        ", 1) WHERE id_pessoa = " + empresa);
    const DataSet da_empresa = database.Execute("SELECT " + da_serie + ", " + ultimo + " FROM empresa WHERE id_pessoa = " + empresa);
    const wxString serie = da_empresa.linhas.at(0)[0];
    const ClassInutilizacao::Numeracao numeracao = { dados.empresa, dados.modelo, ambiente, serie };
    long numero = 0;
    if (dados.numero.ToLong(&numero)) {
        const ClassInutilizacao::Numeracao anterior = DonaDoNumero(dados);
        if (anterior.empresa == dados.empresa && anterior.modelo == dados.modelo && dados.serie == serie && dados.ambiente == ambiente &&
                !ClassInutilizacao::Resolvido(database, numeracao, numero)) {
            return;
        }
        if (!anterior.empresa.empty()) {
            ClassInutilizacao::Abandonar(database, anterior, numero, L"A nota passou a usar outro número, em outra série, ambiente, modelo ou empresa");
        }
        dados.numero.clear();
    }
    numero = 0;
    da_empresa.linhas[0][1].ToLong(&numero);
    const wxString desta_serie = "SELECT 1 FROM nota_fiscal WHERE id_empresa = " + empresa + " AND modelo = " + dados.modelo + " AND serie = " + serie +
        " AND ambiente = " + ambiente + " AND numero = ";
    do { // pula os que outras notas do ERP ja usaram, se alguem voltou o ultimo numero da empresa
        numero++;
        while (const long ultimo_da_faixa = ClassInutilizacao::Resolvido(database, numeracao, numero)) {
            numero = ultimo_da_faixa + 1;
        }
    } while (!database.Execute(desta_serie + wxString::Format("%ld LIMIT 1", numero)).linhas.empty());
    if (numero > ClassInutilizacao::MAIOR_NUMERO) {
        throw ERPException(L"Os números desta série acabaram. Mude a série na aba Emissão de notas do cadastro da empresa.");
    }
    database.Execute("UPDATE empresa SET " + ultimo + " = " + wxString::Format("%ld", numero) + " WHERE id_pessoa = " + empresa);
    dados.numero = wxString::Format("%ld", numero);
    dados.serie = serie;
    dados.ambiente = ambiente;
    dados.chave.clear();
}

// A nota rejeitada pode ter mudado de modelo ou de empresa depois de pegar o numero: a chave diz de quem ele e.
ClassInutilizacao::Numeracao ClassEmissorNFe::DonaDoNumero(const Dados& dados) const
{
    ClassInutilizacao::Numeracao dona = { dados.empresa, dados.modelo, dados.ambiente, dados.serie };
    if (dados.chave.length() != 44) {
        return dona;
    }
    dona.modelo = dados.chave.Mid(20, 2);
    const wxString documento = dados.chave.Mid(6, 14); // o CPF tem tres zeros na frente
    const DataSet empresas = database.Execute("SELECT e.id_pessoa FROM empresa e JOIN pessoa p ON p.id = e.id_pessoa WHERE p.cpf_cnpj IN (" +
        database.Escapar(documento) + ", " + database.Escapar(documento.Mid(3)) + ") ORDER BY CASE WHEN e.id_pessoa = " + database.Escapar(dados.empresa) +
        " THEN 0 ELSE 1 END LIMIT 1");
    dona.empresa = empresas.linhas.empty() ? wxString() : empresas.linhas[0][0];
    return dona;
}

std::string ClassEmissorNFe::Preparar(Dados& dados, const ClassSefaz& sefaz)
{
    ClassCadastro cadastro("nota_fiscal", database);
    const ClassCadastro::Json nota = cadastro.Ler(dados.id);
    ClassNotaFiscal(database).Conferir(nota);
    ClassNotaDevolucao(database).EnsaiarAutorizacao(dados.id);
    const bool entregue = dados.SemSefaz() && dados.chave.length() == 44 && dados.chave[34] == '9';
    if (dados.EhNFCe()) {
        ClassNFCe::Conferir(database, nota, entregue ? dados.contingencia : wxString());
    }

    Transacao transacao(database);
    // Outra pessoa pode ter emitido agora mesmo.
    if (database.Execute("UPDATE nota_fiscal SET situacao = '" + wxString(dados.SemSefaz() ? "T" : "E") + "', protocolo = NULL, cstat = NULL, motivo = NULL, ts_autorizacao = NULL, " + Edicao(database) +
            " WHERE id = " + dados.id + " AND situacao IN ('R', 'J')").linhas_afetadas != 1) {
        throw ERPException(L"A nota mudou de situação enquanto estava na tela. Abra de novo.");
    }
    Numerar(dados, sefaz);

    ClassNFe::Emissao emissao;
    emissao.ambiente = sefaz.Ambiente();
    emissao.codigo_uf = sefaz.CodigoUF();
    dados.serie.ToInt(&emissao.serie);
    dados.numero.ToLong(&emissao.numero);
    // Com o mesmo numero, o mesmo codigo: a Sefaz reconhece a nota se um envio anterior tiver chegado.
    emissao.codigo = dados.chave.length() == 44 ? dados.chave.Mid(35, 8) : ClassNFe::NovoCodigo(emissao.numero);
    if (dados.SemSefaz() || dados.NaSVC()) {
        dados.forma.ToInt(&emissao.forma);
        emissao.contingencia = dados.contingencia;
        emissao.motivo = dados.motivo;
    }
    ClassNFe montagem(database, cadastro.Estrutura(), nota, emissao);
    const std::string info = montagem.Montar();
    const std::string nfe = Assinar("NFe", "", info, sefaz.Certificado(),
        dados.EhNFCe() ? ClassNFCe::Suplemento(info, sefaz.UF(), sefaz.Certificado()) : std::string());
    ClassXmlNFe::ConferirNoEsquema(nfe);
    dados.chave = montagem.Chave();

    database.Execute("UPDATE nota_fiscal SET serie = " + dados.serie + ", numero = " + dados.numero + ", ambiente = " + dados.ambiente +
        ", chave = " + database.Escapar(dados.chave) + ", forma_emissao = " + (dados.SemSefaz() || dados.NaSVC() ? dados.forma + ", ts_contingencia = " + database.Escapar(dados.contingencia) +
        ", motivo_contingencia = " + database.Escapar(dados.motivo) : wxString("1, ts_contingencia = NULL, motivo_contingencia = NULL")) + " WHERE id = " + dados.id);
    GravarXML(database, dados.id, wxString(), nfe);
    transacao.Confirmar();
    return nfe;
}

// A parte assinada chega na forma canonica, com o xmlns. Dentro do elemento, que ja tem o mesmo, ele sai dali.
std::string ClassEmissorNFe::Assinar(const std::string& nome, const std::string& atributos, const std::string& info, const ClassCertificado& certificado,
    const std::string& suplemento)
{
    const std::string xmlns = std::string(" xmlns=\"") + NAMESPACE + "\"";
    const size_t inicio = info.find(" Id=\"");
    const std::string id = info.substr(inicio + 5, info.find('"', inicio + 5) - inicio - 5);
    const std::string assinado = "<SignedInfo xmlns=\"http://www.w3.org/2000/09/xmldsig#\">"
        "<CanonicalizationMethod Algorithm=\"http://www.w3.org/TR/2001/REC-xml-c14n-20010315\"></CanonicalizationMethod>"
        "<SignatureMethod Algorithm=\"http://www.w3.org/2000/09/xmldsig#rsa-sha1\"></SignatureMethod>"
        "<Reference URI=\"#" + id + "\"><Transforms>"
        "<Transform Algorithm=\"http://www.w3.org/2000/09/xmldsig#enveloped-signature\"></Transform>"
        "<Transform Algorithm=\"http://www.w3.org/TR/2001/REC-xml-c14n-20010315\"></Transform></Transforms>"
        "<DigestMethod Algorithm=\"http://www.w3.org/2000/09/xmldsig#sha1\"></DigestMethod>"
        "<DigestValue>" + ClassCertificado::ResumoSHA1(info) + "</DigestValue></Reference></SignedInfo>";
    const std::string da_assinatura = " xmlns=\"http://www.w3.org/2000/09/xmldsig#\"";
    std::string dentro = assinado, sem_xmlns = info;
    dentro.erase(dentro.find(da_assinatura), da_assinatura.length());
    sem_xmlns.erase(sem_xmlns.find(xmlns), xmlns.length());
    return "<" + nome + xmlns + atributos + ">" + sem_xmlns + suplemento + "<Signature" + da_assinatura + ">" + dentro + "<SignatureValue>" + certificado.Assinar(assinado) +
        "</SignatureValue><KeyInfo><X509Data><X509Certificate>" + certificado.Base64() + "</X509Certificate></X509Data></KeyInfo></Signature></" + nome + ">";
}

// ---- Envio e resposta

ClassEmissorNFe::Resultado ClassEmissorNFe::Enviar(const Dados& dados, ClassSefaz& sefaz, const std::string& nfe)
{
    const ClassSefaz::Resposta resposta = sefaz.Autorizar(nfe, dados.id);
    if (!resposta.enviou) { // nem chegou la: a nota volta a poder ser mudada, e guarda o numero
        Mudar(dados, dados.Volta(), resposta);
        return { false, L"A nota não foi enviada.\n\n" + resposta.erro, true };
    }
    if (!resposta.erro.empty() || Um(resposta.cstat, { 103, 105, 204, 999 })) {
        // Sem resposta certa, ou ja estava la: a consulta diz como ficou.
        return Consultar(dados, sefaz, nfe, false);
    }
    if (Um(resposta.cstat, { 100, 150 })) {
        return Autorizada(dados, nfe, ClassSefaz::Elemento(resposta.xml, "protNFe"));
    }
    if (Um(resposta.cstat, { 108, 109, 113, 114, 656 })) { // parada, SVC desligada, ou pedidos demais: nada foi processado
        Mudar(dados, dados.Volta(), resposta);
        return { false, L"A Sefaz não está recebendo notas agora. A nota não foi enviada, e você pode tentar de novo mais tarde.\n\n" + resposta.Texto(), true };
    }
    // Numero de outra nota, inutilizado ou denegado: este nao serve mais.
    return Rejeitada(dados, resposta, Um(resposta.cstat, { 110, 205, 206, 301, 302, 303, 539 }));
}

ClassEmissorNFe::Resultado ClassEmissorNFe::Consultar(Dados dados, ClassSefaz& sefaz, const std::string& nfe, bool reenviar)
{
    ClassSefaz::Resposta resposta = sefaz.Consultar(dados.chave, dados.id);
    if (dados.NaSVC() && (!resposta.erro.empty() || Um(resposta.cstat, { 108, 109, 113, 114 }))) { // a SVC manda para o estado o que autorizou
        const bool desligada = Um(resposta.cstat, { 113, 114 });
        sefaz.Contingencia(false);
        resposta = sefaz.Consultar(dados.chave, dados.id);
        if (resposta.cstat == 217) {
            // Ela pode demorar para mandar: so depois de um tempo e certo que a nota nao foi autorizada.
            wxString fuso;
            wxDateTime desde;
            if (desligada && desde.ParseISOCombined(dados.contingencia.Left(19), ' ') && ClassNFe::Agora(sefaz.UF(), fuso) - desde > wxTimeSpan::Hour()) {
                Mudar(dados, "R", resposta);
                return { false, L"A nota não chegou na contingência, que já foi desligada. Ela voltou a ser um rascunho, e você pode emitir de novo." };
            }
            Mudar(dados, "E", resposta);
            return { false, L"A nota foi enviada pela contingência, e ainda não aparece na Sefaz do estado. Isso pode demorar até uma hora. Clique em Emitir mais "
                L"tarde, para consultar de novo.\n\n" + resposta.Texto() };
        }
    }
    if (Um(resposta.cstat, { 100, 150 })) {
        const std::string protocolo = ClassSefaz::Elemento(resposta.xml, "protNFe");
        const wxString resumo = ClassSefaz::Tag(protocolo, "digVal");
        if (!resumo.empty() && resumo != ClassSefaz::Tag(nfe, "DigestValue")) {
            ClassSefaz::Resposta outra = resposta;
            outra.xmotivo = L"A Sefaz já tem uma nota autorizada com este número, e o conteúdo dela é outro.";
            return Rejeitada(dados, outra, true);
        }
        return Autorizada(dados, nfe, protocolo);
    }
    if (Um(resposta.cstat, { 101, 151, 155 })) {
        return { false, L"Esta nota está cancelada na Sefaz.\n\n" + resposta.Texto() + Cancelada(dados, resposta) };
    }
    if (Um(resposta.cstat, { 110, 205, 301, 302, 303 })) {
        return Rejeitada(dados, resposta, true);
    }
    if (resposta.cstat == 217 && reenviar) { // nao consta: o envio anterior nao chegou
        if (!dados.EhNFCe()) {
            return Enviar(dados, sefaz, nfe);
        }
        Mudar(dados, "R", resposta); // a Sefaz so aceita a NFC-e com a hora do envio, e o XML e feito de novo
        dados.situacao = "R";
        const std::string outra = Preparar(dados, sefaz);
        return Enviar(dados, sefaz, outra);
    }
    if (dados.SemSefaz()) { // nada se perde: a proxima transmissao confere
        Mudar(dados, "T", resposta);
        return { false, L"Ainda não dá para saber se a Sefaz recebeu a nota. Ela continua em contingência, e você pode transmitir de novo daqui a pouco.\n\n" +
            resposta.Texto(), true };
    }
    Mudar(dados, "E", resposta);
    return { false, (resposta.cstat == 217 ? wxString(L"A nota ainda não consta na Sefaz. Clique em Emitir: o ERP consulta mais uma vez e, se for o caso, envia de novo.") :
        wxString(L"Ainda não dá para saber se a Sefaz autorizou a nota. Ela fica como Enviada, sem poder ser mudada. "
            L"Clique em Emitir daqui a pouco: o ERP consulta a Sefaz antes de enviar de novo.")) + "\n\n" + resposta.Texto(), dados.EhNFCe() || resposta.cstat != 217 };
}

ClassEmissorNFe::Resultado ClassEmissorNFe::Autorizada(const Dados& dados, const std::string& nfe, const std::string& protocolo)
{
    ClassSefaz::Resposta resposta;
    long codigo = 0;
    ClassSefaz::Tag(protocolo, "cStat").ToLong(&codigo);
    resposta.cstat = static_cast<int>(codigo);
    resposta.xmotivo = ClassSefaz::Tag(protocolo, "xMotivo");
    const wxString numero = ClassSefaz::Tag(protocolo, "nProt");
    wxString quando = ClassSefaz::Tag(protocolo, "dhRecbto").Left(19);
    quando.Replace("T", " ");
    if (protocolo.empty() || numero.empty() || ClassSefaz::Tag(protocolo, "chNFe") != dados.chave) {
        throw ERPException(L"A Sefaz respondeu que a nota está autorizada, mas o protocolo não é o dela. Clique em Emitir para consultar de novo.");
    }
    Transacao transacao(database);
    Mudar(dados, "A", resposta, ", protocolo = " + database.Escapar(numero) + ", ts_autorizacao = " + database.Escapar(quando));
    GravarXML(database, dados.id, wxString(), std::string("<?xml version=\"1.0\" encoding=\"UTF-8\"?><nfeProc xmlns=\"") + NAMESPACE + "\" versao=\"4.00\">" + nfe +
        protocolo + "</nfeProc>");
    ClassNotaDevolucao(database).NotaAutorizada(dados.id);
    transacao.Confirmar();
    wxString mensagem = dados.Nome() + (dados.NaSVC() ? L" autorizada em contingência, pela " + ClassSefaz::NomeSVC(dados.forma == "6" ? 6 : 7) + "," :
        wxString(" autorizada")) + wxString::Format(L" em homologação, sem valor fiscal.\n\nProtocolo %s.", numero);
    mensagem += ClassNotaDevolucao(database).Acompanhar(dados.id);
    const DataSet anteriores = dados.SemSefaz() || dados.NaSVC() ? database.Execute("SELECT id FROM nota_fiscal WHERE u_delete IS NULL AND situacao = 'E' AND id_substituta = " +
        dados.id) : DataSet();
    for (const std::vector<wxString>& linha : anteriores.linhas) {
        try {
            const Dados anterior = Ler(linha[0]);
            mensagem += "\n\n" + (dados.NaSVC() ? anterior.Nome() + L" ficou sem resposta, e precisa ser conferida quando a Sefaz do estado voltar. O aviso no "
                L"alto da tela de Notas fiscais lembra você." : Resolver(anterior, dados).mensagem);
        }
        catch (const ERPException& e) { // esta ja esta autorizada
            mensagem += "\n\n" + e.Mensagem();
        }
    }
    return { true, mensagem };
}

ClassEmissorNFe::Resultado ClassEmissorNFe::Rejeitada(const Dados& dados, const ClassSefaz::Resposta& resposta, bool sem_numero)
{
    Transacao transacao(database);
    long numero = 0;
    if (sem_numero && dados.numero.ToLong(&numero)) {
        ClassInutilizacao::JaUsado(database, { dados.empresa, dados.modelo, dados.ambiente, dados.serie }, numero, resposta.cstat, resposta.xmotivo);
    }
    Mudar(dados, "J", resposta, sem_numero ? ", numero = NULL, chave = NULL" : "");
    transacao.Confirmar();
    return { false, L"A Sefaz rejeitou a nota:\n\n" + resposta.Texto() + "\n\n" + (dados.SemSefaz() && !sem_numero ?
        L"Clique em Editar, acerte e emita de novo. O número e a data continuam os mesmos. O cliente já tem a nota impressa: não mude os valores, os impostos "
        L"nem quem comprou." : sem_numero ?
        L"O número dela não pode mais ser usado, e ela vai receber outro quando você emitir de novo." :
        L"Clique em Editar, acerte e emita de novo. O número continua o mesmo.") };
}

wxString ClassEmissorNFe::Cancelada(const Dados& dados, const ClassSefaz::Resposta& resposta)
{
    Mudar(dados, "C", resposta);
    return ClassNotaDevolucao(database).NotaCancelada(dados.id);
}

void ClassEmissorNFe::Mudar(const Dados& dados, const wxString& situacao, const ClassSefaz::Resposta& resposta, const wxString& mais)
{
    const wxString motivo = resposta.erro.empty() ? resposta.xmotivo : resposta.erro;
    database.Execute("UPDATE nota_fiscal SET situacao = '" + situacao + "', cstat = " + (resposta.cstat ? wxString::Format("%d", resposta.cstat) :
        wxString("NULL")) + ", motivo = " + (motivo.empty() ? wxString("NULL") : database.Escapar(motivo.Left(255))) + mais + ", " + Edicao(database) +
        " WHERE id = " + dados.id);
}

// ---- XML

void ClassEmissorNFe::GravarXML(ClassDatabase& database, const wxString& nota, const wxString& evento, const std::string& xml)
{
    const wxString conteudo = "X'" + ParaHexadecimal(xml) + "'";
    const DataSet atual = database.Execute("SELECT id FROM nota_fiscal_xml WHERE u_delete IS NULL AND id_evento " +
        (evento.empty() ? wxString("IS NULL") : "= " + evento) + " AND id_nota_fiscal = " + nota + " ORDER BY id DESC LIMIT 1");
    if (!atual.linhas.empty()) {
        database.Execute("UPDATE nota_fiscal_xml SET xml = " + conteudo + ", " + Edicao(database) + " WHERE id = " + atual.linhas[0][0]);
        return;
    }
    database.Execute("INSERT INTO nota_fiscal_xml(id_nota_fiscal, id_evento, xml, u_insert, ts_insert) VALUES(" + nota + ", " +
        (evento.empty() ? wxString("NULL") : evento) + ", " + conteudo + ", " +
        (database.Usuario() ? wxString::Format("%lld", database.Usuario()) : wxString("NULL")) + ", " + database.SqlAgora() + ")");
}

ClassEmissorNFe::Arquivo ClassEmissorNFe::LerXML(ClassDatabase& database, const wxString& nota)
{
    const DataSet dados = database.Execute("SELECT HEX(x.xml), n.chave, n.situacao FROM nota_fiscal_xml x JOIN nota_fiscal n ON n.id = x.id_nota_fiscal "
        "WHERE x.u_delete IS NULL AND x.id_evento IS NULL AND x.id_nota_fiscal = " + database.Escapar(nota) + " ORDER BY x.id DESC LIMIT 1");
    if (dados.linhas.empty() || dados.linhas[0][0].empty()) {
        throw ERPException(L"Esta nota ainda não tem o XML. Ele é feito ao emitir.");
    }
    const std::vector<wxString>& linha = dados.linhas[0];
    return { (linha[1].empty() ? "nota-" + nota : linha[1]) + (linha[2] == "A" || linha[2] == "C" ? "-procNFe.xml" : "-NFe.xml"),
        DeHexadecimal(linha[0]) };
}
