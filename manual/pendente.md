# O que falta no manual

O manual está pausado desde 26/12/2026. Foi atualizado a pedido em 27/12/2026, em 29/12/2026 e em 31/12/2026, e continua pausado: só mude de novo quando o ivan pedir.
Até lá, cada etapa anota aqui, em poucas linhas, o que mudou para o usuário: a tela, o menu e o que ela faz de novo.

O manual já inclui tudo até 31/12/2026: os cadastros, o estoque, as notas fiscais (etapas 1 a 6 do emissor), o manifesto do destinatário e o financeiro (etapas 1 a 6).

## Mudanças

- **Inutilização de números** (31/12/2026): tela nova em Operações > Fiscais, com a permissão "Inutilizar os números de nota sem uso". O botão Números sem uso mostra os números da NF-e e da NFC-e que foram pulados ou ficaram de notas excluídas, com o prazo na Sefaz. Em Resolver, o ERP pede a inutilização à Sefaz ou, em AC, BA e SP, só guarda o motivo. Também dá para dizer que foram usados em outro programa. Enviar de novo repete um pedido sem resposta, e Salvar XML guarda o pedido homologado para o contador.
- **Notas fiscais** (31/12/2026): um aviso aparece no alto quando há números para inutilizar com o prazo no mês ou vencido, com o botão Ver os números. O aviso ao excluir uma nota com número muda conforme o estado, e a nota que muda de modelo, de empresa ou de série pega outro número.
- **Contingência da NF-e** (31/12/2026): quando a Sefaz do estado não responde, o ERP oferece emitir pela SVC, se o estado a tiver ligado, e a nota sai autorizada na hora. Também fica em Mais > Emitir em contingência. A nota que ficou sem resposta sai em uma cópia, com outro número, e um aviso no alto da tela lembra de conferir a primeira: o botão Conferir agora (ou Mais > Conferir as notas sem resposta) cancela a que a Sefaz tinha autorizado. O DANFE diz a contingência e o motivo.
- **Nota complementar** (31/12/2026): em uma nota autorizada, Mais > Fazer nota complementar. Escolha se faltou preço, quantidade ou imposto e digite o que faltou em cada item; a nota nova abre preenchida, para conferir, gravar e emitir. Só aumenta. Vale também para uma NFC-e, e a complementar sai sempre como NF-e. Se a original é de outro programa, digite a nota com a natureza Complemento de nota e a chave dela na aba Referências.
- **Devolução digitada à mão** (31/12/2026): já vem cadastrada também a natureza Devolução de compra de mercadoria. Ao gravar, o ERP exige a chave da nota de origem, em todos os itens ou uma só na aba Referências, e não aceita forma de pagamento, a não ser Sem pagamento.
- **Prazo da NFC-e em contingência** (31/12/2026): o ERP mostra até quando cada NFC-e emitida sem a Sefaz precisa ser transmitida: 24 horas em PE e no PR, e o primeiro dia útil seguinte nos outros estados. O aviso aparece também na janela principal, ao entrar. Ver as notas (ou Mais > Ver as notas em contingência) abre a lista, com as vencidas em vermelho, de onde se transmite ou se abre a nota.
- **Empresas** (31/12/2026): saiu o campo Forma de emissão, e o Testar Sefaz mostra se a contingência está ligada.
- **Entrada de compra** (01/01/2027): tela nova em Operações > Compras, com a permissão de mesmo nome. Digite a nota (ou escolha Sem nota), os itens, os lotes, os valores e as parcelas. A chave de acesso preenche o documento, a série, o número e o fornecedor. O ERP divide o frete, o desconto e o resto entre os itens, calcula o custo de cada produto e avisa o que falta. Gerar parcelas divide o total, pela condição de pagamento escolhida ou pelo primeiro vencimento e a quantidade. A compra ainda não entra no estoque nem no contas a pagar.
- **Condições de pagamento** (01/01/2027): tela nova em Cadastros > Financeiro, com a permissão de mesmo nome. Cada parcela tem os dias e, se quiser, o percentual, contados em dias corridos, fora o mês, fora a quinzena ou fora a semana. Sobra de centavos diz se eles ficam na última parcela, na primeira ou um em cada. Montar parcelas inclui várias de uma vez, e Testar mostra os vencimentos e os valores sem gravar. Já vêm À vista, 30, 30/60 e 30/60/90 dias.
- **Produtos** (01/01/2027): na aba Preço, Markup (%) e Ao Atualizar Custo; botão Histórico de preços; marca Não controla estoque; aba Fornecedores, só para ver.
- **Fornecedores** (01/01/2027): aba Produtos, com o código, a unidade e o fator que o fornecedor usa e o produto do ERP. A compra preenche sozinha.
- **Empresas** (01/01/2027): aba Compras, com o que entra no custo dos produtos comprados.

## Imagens

- As de `produto`, `gerar-grade`, `movimento-estoque`, `saldo-estoque`, `empresa`, `empresa-cadastro`, `nota`, `nota-item`, `nota-email`, `danfe`, `danfe-nfce`, `usuarios`, `manifesto`, `conta-corrente`, `plano-contas`, `conta-pagar`, `parcelas`, `pagar-contas`, `remanejar`, `extrato`, `conciliacao`, `fluxo-caixa` e `resultado` foram feitas no Linux. As outras são do Windows. Para o lançamento, refaça todas no mesmo sistema.
