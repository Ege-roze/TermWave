"""Controlled HTTP audio -> real yt-dlp -> minimal FFmpeg -> TermWave publish.

Requires native yt-dlp and scripts/build-online-codec.sh native. Does not
exercise YouTube's authentication/extraction, which needs separate live tests.
"""
import contextlib
import functools
import http.server
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import threading


def main():
    executable, fixtures, codecs = map(pathlib.Path,sys.argv[1:])
    real_yt = shutil.which("yt-dlp")
    if not real_yt:
        raise RuntimeError("yt-dlp required for integration test")
    with tempfile.TemporaryDirectory(prefix="termwave-pipeline-") as d:
        root=pathlib.Path(d)
        music=root/"music";music.mkdir()
        web=root/"web";web.mkdir()
        shutil.copyfile(fixtures/"aac.m4a",web/"audio.m4a")
        subprocess.run(["ffmpeg","-v","error","-i",str(fixtures/"gap-a.wav"),"-c:a","libopus",str(web/"audio.webm")],check=True)
        class Quiet(http.server.SimpleHTTPRequestHandler):
            def log_message(self,*args):pass
        handler=functools.partial(Quiet,directory=str(web))
        server=http.server.ThreadingHTTPServer(("127.0.0.1",0),handler)
        thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
        try:
            tools=root/"tools";tools.mkdir()
            for name in ("ffmpeg","ffprobe"):
                (tools/name).symlink_to((codecs/name).resolve())
            if shutil.which("deno"):(tools/"deno").symlink_to(shutil.which("deno"))
            wrapper=tools/"yt-dlp"
            service = root/"online"
            shutil.copytree(fixtures/"online",service)
            env=dict(os.environ,TERMWAVE_ONLINE_FIXTURES=str(service),TERMWAVE_TOOLS_DIR=str(tools))
            for kind in ("m4a","webm"):
                url=f"http://127.0.0.1:{server.server_port}/audio.{kind}"
                if kind == "webm":
                    (service/"music.json").write_text('{"contents":[]}')
                host = "www" if kind == "webm" else "music"
                wrapper.write_text("#!"+sys.executable+"\nimport os,sys\n"+
                    "if sys.argv[-1].startswith('ytsearch'):\n"
                    " print('{\"entries\":[{\"id\":\"TestVideo01\",\"title\":\"Kevin MacLeod - Test Song 0 (Official Video)\"}]}')\n"
                    " sys.exit(0)\n"+
                    f"assert sys.argv[-1].startswith('https://{host}.youtube.com/watch?v=')\n"+
                    f"os.execv({real_yt!r},[{real_yt!r}]+sys.argv[1:-1]+[{url!r}])\n")
                wrapper.chmod(0o755)
                p=subprocess.run([str(executable.resolve()),"live",str(music)],env=env,capture_output=True,text=True,timeout=90)
                if p.returncode:raise RuntimeError(p.stdout+"\n"+p.stderr)
                print(f"{host}.youtube.com routing, {kind}: actual yt-dlp download + minimal FFmpeg MP3 conversion + tags/cover/publish passed")
            tracks=list((music/"TermWave"/"Music").glob("*.mp3"))
            assert len(tracks)==2 and tracks[0].name!=tracks[1].name
            for path in tracks:
                subprocess.run(["ffmpeg","-v","error","-i",str(path),"-f","null","-"],check=True)
            assert len(list(music.rglob("cover.image")))==2
            assert not list((music/"TermWave"/".partial").iterdir())
            print("Independent decode, duplicate filename preservation and staging cleanup passed")
        finally:
            server.shutdown();server.server_close();thread.join()


if __name__=="__main__":main()
