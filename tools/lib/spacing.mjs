import ts from 'typescript';

function isMethod(member) {
  return (
    ts.isMethodDeclaration(member) ||
    ts.isMethodSignature(member) ||
    ts.isConstructorDeclaration(member) ||
    ts.isGetAccessorDeclaration(member) ||
    ts.isSetAccessorDeclaration(member) ||
    (ts.isPropertyDeclaration(member) &&
      member.initializer &&
      (ts.isArrowFunction(member.initializer) || ts.isFunctionExpression(member.initializer)))
  );
}

function fieldGroup(member) {
  if (!ts.isPropertyDeclaration(member) || isMethod(member)) {
    return undefined;
  }
  return member.modifiers?.some((modifier) => modifier.kind === ts.SyntaxKind.StaticKeyword)
    ? 'static fields'
    : 'instance fields';
}

function statementGroup(statement) {
  if (ts.isImportDeclaration(statement) || ts.isImportEqualsDeclaration(statement)) {
    return 'imports';
  }
  if (ts.isExportDeclaration(statement) || ts.isExportAssignment(statement)) {
    return 'exports';
  }
  return undefined;
}

function isTypeDeclaration(statement) {
  return (
    ts.isInterfaceDeclaration(statement) ||
    ts.isTypeAliasDeclaration(statement) ||
    (statement.flags & ts.NodeFlags.Ambient) !== 0
  );
}

const caseModifiers = new Set([
  'only',
  'skip',
  'todo',
  'fails',
  'fail',
  'fixme',
  'concurrent',
  'sequential',
  'each',
  'for',
  'skipIf',
  'runIf',
]);

const testHooks = new Set(['beforeAll', 'beforeEach', 'afterEach', 'afterAll']);

function isTestBlock(statement) {
  if (!ts.isExpressionStatement(statement) || !ts.isCallExpression(statement.expression)) {
    return false;
  }
  const call = statement.expression;
  let callee = call.expression;
  if (ts.isIdentifier(callee) && testHooks.has(callee.text)) {
    return true;
  }
  if (ts.isPropertyAccessExpression(callee) && testHooks.has(callee.name.text)) {
    return ts.isIdentifier(callee.expression) && callee.expression.text === 'test';
  }
  // Playwright also uses test.skip(condition, reason) inside a running test.
  if (
    ts.isPropertyAccessExpression(callee) &&
    ['skip', 'fail', 'fixme'].includes(callee.name.text) &&
    (call.arguments.length < 2 || ts.isStringLiteralLike(call.arguments.at(-1)))
  ) {
    return false;
  }
  while (!ts.isIdentifier(callee)) {
    if (ts.isTaggedTemplateExpression(callee)) {
      callee = callee.tag;
    } else if (
      ts.isCallExpression(callee) ||
      (ts.isPropertyAccessExpression(callee) && caseModifiers.has(callee.name.text))
    ) {
      callee = callee.expression;
    } else {
      return false;
    }
  }
  return callee.text === 'it' || callee.text === 'test';
}

export function applySpacing(path, text) {
  const testFile = /\.(?:test|spec)\.[cm]?[jt]sx?$/.test(path);
  const file = ts.createSourceFile(path, text, ts.ScriptTarget.Latest);
  const edits = [];
  const newline = text.includes('\r\n') ? '\r\n' : '\n';

  function setSpacing(next, reason, blank = true) {
    // Start after any inline comment, before docs, directives and decorators.
    const start = next.getFullStart();
    const end = ts.getTrailingCommentRanges(text, start)?.at(-1)?.end ?? start;
    const target = ts.getLeadingCommentRanges(text, start)?.[0].pos ?? next.getStart(file);
    const gap = text.slice(end, target);
    // Replace only line breaks and intervening whitespace, leaving indentation intact.
    if (!/^\s*$/.test(gap)) {
      return;
    }
    const length = gap.lastIndexOf('\n') + 1;
    const insertion = blank ? newline.repeat(2) : newline;
    if (gap.slice(0, length) === insertion) {
      return;
    }
    edits.push({
      offset: end,
      length,
      insertion,
      line: file.getLineAndCharacterOfPosition(target).line + 1,
      reason,
    });
  }

  function spaceGroups(next, previousGroup, group, boundary) {
    if (group && group === previousGroup) {
      setSpacing(next, 'no blank line between ' + group, false);
    } else {
      setSpacing(next, 'one blank line ' + boundary);
    }
  }

  function visit(node) {
    if (ts.isSourceFile(node) || ts.isModuleBlock(node) || ts.isBlock(node)) {
      const { statements } = node;
      for (let i = 1; i < statements.length; i++) {
        const previous = statementGroup(statements[i - 1]);
        const group = statementGroup(statements[i]);
        if (previous || group) {
          spaceGroups(statements[i], previous, group, 'around ' + (previous || group));
        } else if (isTypeDeclaration(statements[i - 1]) !== isTypeDeclaration(statements[i])) {
          setSpacing(statements[i], 'one blank line between runtime code and type declarations');
        } else if (testFile && isTestBlock(statements[i - 1]) && isTestBlock(statements[i])) {
          setSpacing(statements[i], 'one blank line between test cases and hooks');
        }
      }
    } else if (ts.isClassLike(node)) {
      let previous;
      for (const member of node.members) {
        if (ts.isSemicolonClassElement(member)) {
          continue;
        }
        if (previous) {
          spaceGroups(
            member,
            fieldGroup(previous),
            fieldGroup(member),
            'between methods and field groups',
          );
        }
        previous = member;
      }
    } else if (
      ts.isInterfaceDeclaration(node) ||
      ts.isTypeLiteralNode(node) ||
      ts.isObjectLiteralExpression(node)
    ) {
      const members = ts.isObjectLiteralExpression(node) ? node.properties : node.members;
      for (let i = 1; i < members.length; i++) {
        if (isMethod(members[i - 1]) && isMethod(members[i])) {
          setSpacing(members[i], 'one blank line between methods');
        }
      }
    }
    ts.forEachChild(node, visit);
  }

  visit(file);
  // Nested classes and object literals may be visited after their containing members.
  edits.sort((a, b) => a.offset - b.offset);
  let result = '',
    cursor = 0;
  for (const { offset, length, insertion } of edits) {
    result += text.slice(cursor, offset) + insertion;
    cursor = offset + length;
  }
  return { text: result + text.slice(cursor), edits };
}
