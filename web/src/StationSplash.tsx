// The window while it waits for its station: the kit's Splash with what the station's start says (splash.ts), and
// under it what can be done: Install the toolkits the start failed for, or open the flow without a station.
import { Key, Splash } from "@paperboatlab/ui";
import { useEffect, useMemo, useState } from "react";
import type { MessageId, Values } from "./messages.ts";
import { loadingDetail, splashWords, words } from "./splash.ts";
import type { useStationStart } from "./stationStart.ts";

/** The line under "Loading …", counting by itself. */
function LoadingDetail({ since, url }: { since: number; url: string }) {
  const [now, setNow] = useState(Date.now);
  useEffect(() => {
    const t = window.setInterval(() => setNow(Date.now()), 1000);
    return () => window.clearInterval(t);
  }, []);
  // a timer is not read out at each tick
  return <span role="timer">{loadingDetail((now - since) / 1000, url)}</span>;
}

/** `ready`: the station's own flow is here, the last it sends as it says hello (a block added to the canvas before went
 *  when it came); `onReady`: the splash has handed over; `onLog`: its log in the Console; `start`: its start, polled;
 *  `retrying`: the first try found none; `url`: its address; `retry`: start it again (a window that started it);
 *  `without`: open the flow without a station (a window opened on one); `failed`: say an error. */
export function StationSplash({
  ready,
  onReady,
  onLog,
  start,
  retrying,
  url,
  retry,
  without,
  failed,
}: {
  ready: boolean;
  onReady: () => void;
  onLog: () => void;
  start: ReturnType<typeof useStationStart>;
  retrying: boolean;
  url: string;
  retry?: () => void;
  without?: () => void;
  failed: (id: MessageId, err: unknown, params?: Values) => void;
}) {
  const { failed: startFailed, installing, needs } = start;
  const waits = !!startFailed?.waits; // nothing failed: the key that starts it, and no log of a failure
  const said = splashWords({ installing, stage: start.stage, failed: startFailed, retrying, url });
  // One element for the whole load: at every new `detail` the kit's splash starts anew the wait after which it says
  // "Taking longer than usual" and offers Show log. It types the prop as a string and draws what it gets.
  const since = start.loadingSince;
  const loading = useMemo(() => since !== null && <LoadingDetail since={since} url={url} />, [since, url]);
  return (
    <div className="splash-col">
      <Splash
        app="simplicial"
        ready={ready}
        onReady={onReady}
        onLog={waits ? undefined : onLog}
        failed={!!startFailed && !installing}
        onRetry={retry && !needs && !waits ? retry : undefined}
        say={said.say}
        detail={loading && !startFailed && !installing ? (loading as unknown as string) : said.detail}
      />
      {needs && !installing && (
        <div className="splash-more">
          <Key
            kind="primary"
            onClick={() =>
              start.installNeeds((e) => failed("simplicial.msg.toolkits-not-installed", e, { toolkits: words(needs) }))
            }
          >
            Install {words(needs)}
          </Key>
        </div>
      )}
      {startFailed && !needs && (without || (waits && retry)) && (
        <div className={`splash-more${waits ? " splash-waits" : ""}`}>
          {waits && retry && (
            <Key kind="primary" onClick={retry}>
              Start station
            </Key>
          )}
          {without && (
            <Key kind="quiet" onClick={without}>
              Open without a station
            </Key>
          )}
        </div>
      )}
    </div>
  );
}
