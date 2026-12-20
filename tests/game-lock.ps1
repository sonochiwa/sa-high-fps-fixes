# Acquire before checking processes or touching either disposable game copy.
# Preview releases on launch. The live game then blocks subsequent runs.
function Enter-GameTest {
    $mutex = [Threading.Mutex]::new($false, 'Local\HighFpsFixesGameTests')
    try {
        try { $acquired = $mutex.WaitOne(0) }
        catch [Threading.AbandonedMutexException] { $acquired = $true }
        if (!$acquired) { throw 'Another High FPS Fixes test is running.' }
        return $mutex
    } catch {
        $mutex.Dispose()
        throw
    }
}
