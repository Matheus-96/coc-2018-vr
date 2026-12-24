// What may never reach the public repository. Pure, so it can be tested.

const FORBIDDEN_FILES = /\.(pak|exe|dll|pdb|lib|obj|uasset|umap|uexp|ubulk|sav|dmp|mp4)$|(^|\/)\.env$/i;
const SECRETS = /\b(gh[pousr]_[A-Za-z0-9]{30,}|github_pat_\w{30,}|sk-ant-[\w-]{20,})/;

/**
 * Returns why commits cannot be pushed, or null when they can.
 *
 * @param files every path touched by any of the commits.
 * @param patches messages and diffs of all the commits. Every commit is
 *   pushed, so text removed by a later one still counts.
 */
export function publicProblem(files: string[], patches: string, home: string): string | null {
  const forbidden = files.filter((file) => FORBIDDEN_FILES.test(file));
  if (forbidden.length > 0) return `Arquivos que não podem ir para o repositório: ${forbidden.join(", ")}`;

  const text = patches.toLowerCase();
  const paths = [home, home.replaceAll("\\", "/"), home.replaceAll("\\", "\\\\")];
  if (paths.some((path) => text.includes(path.toLowerCase()))) {
    return "Os commits contêm o caminho da pasta pessoal do usuário.";
  }
  if (SECRETS.test(patches)) return "Os commits contêm algo com formato de token.";
  return null;
}
