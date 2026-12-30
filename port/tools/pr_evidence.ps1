# Use the caller's authenticated GitHub API function. Keep responses in memory.
param(
    [Parameter(Mandatory)][scriptblock]$Request,
    [Parameter(Mandatory)][int]$Number,
    [string]$SelfReview,
    [string]$IndependentReview,
    [switch]$Merged
)

$ErrorActionPreference = 'Stop'
$project = 'repos/OpenCommunityEdition/OpenH2'
$pr = & $Request "$project/pulls/$Number"
if ($Merged) {
    return @{pr = $pr} | ConvertTo-Json -Depth 30 -Compress
}
if (!$SelfReview -or !$IndependentReview) { throw 'Confirm both final reviews first' }

$query = @'
query($number: Int!) {
  repository(owner: "OpenCommunityEdition", name: "OpenH2") {
    pullRequest(number: $number) {
      headRefOid baseRefOid reviewDecision
      reviewThreads(first: 100) {
        pageInfo { hasNextPage }
        nodes { isResolved }
      }
    }
  }
}
'@
$result = & $Request 'graphql' @{query = $query; variables = @{number = $Number}}
if ($result.errors) { throw 'Check review visibility' }
$runs = & $Request "$project/actions/workflows/port.yml/runs?event=pull_request&head_sha=$($pr.head.sha)&per_page=100"
if ($runs.total_count -gt 100 -or $runs.total_count -ne $runs.workflow_runs.Count) { throw 'Incomplete runs' }
$run = $runs.workflow_runs | Sort-Object id -Descending | Select-Object -First 1
if (!$run.id) { throw 'No PR run' }
$jobs = & $Request "$project/actions/runs/$($run.id)/attempts/$($run.run_attempt)/jobs?per_page=100"
$reviews = & $Request "$project/pulls/$Number/reviews?per_page=100"
if ($null -eq $reviews) { throw 'Missing review response' }

@{
    pr = $pr
    run = $run
    jobs = $jobs
    reviews = @($reviews | Select-Object state)
    review = $result.data.repository.pullRequest
    self_review = $SelfReview
    independent_review = $IndependentReview
} | ConvertTo-Json -Depth 30 -Compress
