// How the Board picture's bars say what is used of a board's memory.

const MB = 1024 * 1024;

/** "8.3 of 32 KB", or "of 32 KB" before anything was built. A board with a megabyte or more is said in megabytes, which
 *  is short enough for its bar; while little of it is used, that stays in kilobytes rather than "0.00". */
export function sizeWords(used: number | undefined, all: number): string {
  if (all < MB) return `${used === undefined ? "" : `${(used / 1024).toFixed(1)} `}of ${Math.round(all / 1024)} KB`;
  const some =
    used === undefined ? "" : used < MB / 10 ? `${Math.round(used / 1024)} KB ` : `${(used / MB).toFixed(2)} `;
  return `${some}of ${Number((all / MB).toFixed(1))} MB`;
}
